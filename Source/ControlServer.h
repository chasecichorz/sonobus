// SPDX-License-Identifier: GPLv3-or-later WITH Appstore-exception
//
// ControlServer: a local remote-control interface for SonoBus.
//
// SonoBus listens on a Unix domain socket (only the user who started it may
// connect: the socket file has mode 600 and every connection's user id is
// checked). Clients send one JSON object per line, for example
//
//     {"id": 1, "cmd": "peers"}
//
// and get one JSON object per line back, with the same "id":
//
//     {"id": 1, "ok": true, "peers": [ ... ]}
//
// SonoBus also pushes events (lines with an "event" key) to every connected
// client: people joining and leaving, chat messages, connection results.
// The full protocol is described in doc/control-socket.md.
//
// Threads: a background thread owns the sockets (accepting, reading,
// writing). Every command is carried out on the JUCE message thread, the same
// thread the normal SonoBus window uses, so commands never race the GUI.
// Events from SonoBus's network thread are only turned into text and queued.

#pragma once

#include "JuceHeader.h"
#include "SonobusPluginProcessor.h"

#include <map>

class ControlServer : public SonobusAudioProcessor::ClientListener,
                      private juce::Thread,
                      private juce::Timer
{
public:
    // Things only the application (not the processor) can do. Any of these
    // may be left empty; the matching command then reports that it is not
    // available.
    struct Hooks {
        // the audio device manager of the standalone app
        juce::AudioDeviceManager * deviceManager = nullptr;
        // load a setup file saved with "Save Setup" (returns success)
        std::function<bool(const juce::File &)> loadSetup;
        // write SonoBus's own settings and audio device choice to disk now
        std::function<void()> saveState;
        // when the normal window is open, connecting goes through it, so the
        // window shows what is happening; when empty, ControlServer connects
        // and joins the group by itself (headless mode)
        std::function<void(const AooServerConnectionInfo &)> connectWithInfo;
        // quit the application
        std::function<void()> quit;
    };

    ControlServer(SonobusAudioProcessor & processor, const juce::String & socketPath, Hooks hooks);
    ~ControlServer() override;

    // Creates the socket and starts listening. Returns false (with a reason)
    // if that is impossible, for example when another SonoBus already uses
    // the same path.
    bool start(juce::String & errorMessage);

    juce::String getSocketPath() const { return socketPath; }

    // $XDG_RUNTIME_DIR/sonobus-control.sock (or /tmp/sonobus-control-UID.sock)
    static juce::String getDefaultSocketPath();

    // ClientListener (called on SonoBus's network thread)
    void aooClientConnected(SonobusAudioProcessor *comp, bool success, const juce::String & errmesg) override;
    void aooClientDisconnected(SonobusAudioProcessor *comp, bool success, const juce::String & errmesg) override;
    void aooClientLoginResult(SonobusAudioProcessor *comp, bool success, const juce::String & errmesg) override;
    void aooClientGroupJoined(SonobusAudioProcessor *comp, bool success, const juce::String & group,  const juce::String & errmesg) override;
    void aooClientGroupLeft(SonobusAudioProcessor *comp, bool success, const juce::String & group, const juce::String & errmesg) override;
    void aooClientPeerPendingJoin(SonobusAudioProcessor *comp, const juce::String & group, const juce::String & user) override;
    void aooClientPeerJoined(SonobusAudioProcessor *comp, const juce::String & group, const juce::String & user) override;
    void aooClientPeerJoinFailed(SonobusAudioProcessor *comp, const juce::String & group, const juce::String & user) override;
    void aooClientPeerJoinBlocked(SonobusAudioProcessor *comp, const juce::String & group, const juce::String & user, const juce::String & address, int port) override;
    void aooClientPeerLeft(SonobusAudioProcessor *comp, const juce::String & group, const juce::String & user) override;
    void aooClientError(SonobusAudioProcessor *comp, const juce::String & errmesg) override;
    void aooClientPeerChangedState(SonobusAudioProcessor *comp, const juce::String & mesg) override;
    void sbChatEventReceived(SonobusAudioProcessor *comp, const SBChatEvent & chatevent) override;
    void peerBlockedInfoChanged(SonobusAudioProcessor *comp, const juce::String & username, bool blocked) override;

private:
    struct Client {
        int fd = -1;
        juce::MemoryBlock inbuf;     // bytes read but not yet a whole line
        std::string outbuf;          // bytes waiting to be written
        int levelsIntervalMs = 0;    // 0: no level events
        juce::uint32 lastLevelsStamp = 0;
    };

    // socket thread
    void run() override;
    void acceptClient();
    bool readFromClient(int id);
    bool writeToClient(int id);
    void closeClient(int id);
    void wake();

    // queueing (any thread)
    void sendTo(int clientId, const juce::var & message);
    void broadcast(const juce::var & message);
    void sendEvent(const juce::String & name, juce::DynamicObject::Ptr fields = nullptr);

    // message thread
    void timerCallback() override;
    void handleRequest(int clientId, const juce::String & line);
    juce::var dispatch(int clientId, const juce::var & request);
    void onConnectResult(bool success, const juce::String & errmesg);
    void beginConnect();

    // commands (message thread); each returns the reply object
    juce::var cmdHelp();
    juce::var cmdStatus();
    juce::var cmdConnect(const juce::var & req);
    juce::var cmdDisconnect();
    juce::var cmdLeave();
    juce::var cmdPeers();
    juce::var cmdSetPeer(const juce::var & req);
    juce::var cmdSetMic(const juce::var & req);
    juce::var cmdSetMonitor(const juce::var & req);
    juce::var cmdSetOutput(const juce::var & req);
    juce::var cmdSetDefaultBuffer(const juce::var & req);
    juce::var cmdSetMetronome(const juce::var & req);
    juce::var cmdChat(const juce::var & req);
    juce::var cmdChatHistory(const juce::var & req);
    juce::var cmdRecordStart(const juce::var & req);
    juce::var cmdRecordStop();
    juce::var cmdSaveSetup(const juce::var & req);
    juce::var cmdLoadSetup(const juce::var & req);
    juce::var cmdSaveState();
    juce::var cmdAudio();
    juce::var cmdSetAudio(const juce::var & req);
    juce::var cmdWatchLevels(int clientId, const juce::var & req);
    juce::var cmdQuit();

    juce::var peerInfo(int index);
    juce::var levelsSnapshot();
    int resolvePeer(const juce::var & which, juce::String & error) const;
    void setParam(const juce::String & paramId, float plainValue);
    float getParam(const juce::String & paramId) const;
    void addChatToHistory(const SBChatEvent & event);

    SonobusAudioProcessor & processor;
    juce::String socketPath;
    Hooks hooks;

    int listenFd = -1;
    int wakePipe[2] = { -1, -1 };
    bool createdSocketFile = false;

    juce::CriticalSection clientsLock;
    std::map<int, Client> clients;
    int nextClientId = 1;

    juce::CriticalSection chatLock;
    juce::Array<SBChatEvent> chatHistory;
    static constexpr int maxChatHistory = 500;

    // headless connection state (message thread only)
    AooServerConnectionInfo pendingConnection;
    bool pendingJoin = false;
    int renameAttempts = 0;
    float monitorLevelBeforeOff = 1.0f;

    JUCE_DECLARE_WEAK_REFERENCEABLE(ControlServer)
    JUCE_DECLARE_NON_COPYABLE(ControlServer)
};
