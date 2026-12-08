// SPDX-License-Identifier: GPLv3-or-later
//
// sonobus-aooserver: a minimal SonoBus connection server.
//
// It runs the same AOO connection server that is built into SonoBus
// (SonobusAudioProcessor::startAooServer), as a small program of its own,
// so a group can meet on a local network or a private machine without the
// public sonobus.net server. It only introduces peers to each other; the
// audio goes directly between the SonoBus instances.
//
// Usage: sonobus-aooserver [-p PORT]      (default port 10998)

#include "aoo/aoo.h"
#include "aoo/aoo_net.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

static aoo::net::iserver * gServer = nullptr;
static std::atomic<bool> gQuit { false };

static void onSignal(int)
{
    gQuit = true; // the event thread below asks the server to stop
}

static int32_t handleEvents(void *, const aoo_event ** events, int32_t n)
{
    for (int i = 0; i < n; ++i) {
        switch (events[i]->type) {
        case AOONET_SERVER_USER_JOIN_EVENT: {
            auto e = (const aoonet_server_user_event *) events[i];
            std::printf("user joined: %s\n", e->name);
            break;
        }
        case AOONET_SERVER_USER_LEAVE_EVENT: {
            auto e = (const aoonet_server_user_event *) events[i];
            std::printf("user left: %s\n", e->name);
            break;
        }
        case AOONET_SERVER_GROUP_JOIN_EVENT: {
            auto e = (const aoonet_server_group_event *) events[i];
            std::printf("group joined: %s by %s\n", e->group, e->user);
            break;
        }
        case AOONET_SERVER_GROUP_LEAVE_EVENT: {
            auto e = (const aoonet_server_group_event *) events[i];
            std::printf("group left: %s by %s\n", e->group, e->user);
            break;
        }
        case AOONET_SERVER_ERROR_EVENT: {
            auto e = (const aoonet_server_event *) events[i];
            std::printf("error: %s\n", e->errormsg);
            break;
        }
        default:
            break;
        }
    }
    std::fflush(stdout);
    return 1;
}

int main(int argc, char ** argv)
{
    int port = 10998;
    for (int i = 1; i < argc; ++i) {
        if ((!std::strcmp(argv[i], "-p") || !std::strcmp(argv[i], "--port")) && i + 1 < argc) {
            port = std::atoi(argv[++i]);
        } else if (!std::strcmp(argv[i], "-h") || !std::strcmp(argv[i], "--help")) {
            std::printf("Usage: %s [-p PORT]   (default port 10998)\n", argv[0]);
            return 0;
        } else {
            std::fprintf(stderr, "Unknown option: %s\n", argv[i]);
            return 2;
        }
    }
    if (port <= 0 || port > 65535) {
        std::fprintf(stderr, "Bad port number\n");
        return 2;
    }

    aoo_initialize();

    int32_t err = 0;
    gServer = aoo::net::iserver::create(port, &err);
    if (!gServer) {
        std::fprintf(stderr, "Could not start the server on port %d (error %d)\n", port, (int) err);
        return 1;
    }

    std::signal(SIGINT, onSignal);
    std::signal(SIGTERM, onSignal);

    std::printf("sonobus-aooserver listening on TCP and UDP port %d\n", port);
    std::fflush(stdout);

    std::thread events([] {
        while (!gQuit) {
            if (gServer->events_available() > 0)
                gServer->handle_events(handleEvents, nullptr);
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        gServer->quit();
    });

    gServer->run();
    gQuit = true;
    events.join();

    aoo::net::iserver::destroy(gServer);
    aoo_terminate();
    return 0;
}
