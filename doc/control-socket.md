# The SonoBus control socket

SonoBus can be remote-controlled by another program on the same computer,
through a local Unix domain socket. This is what lets a screen-reader
friendly front end (such as Sona's SonoBus window) run SonoBus without its
graphical window, and it works for scripts too.

It is an addition in this fork (github.com/chasecichorz/sonobus, branch
`main`, first written as branch `control-socket`); upstream SonoBus 1.7.2
has `--headless` but no way to control it once it runs.

## Starting it

    sonobus --headless --control-socket default
    sonobus --headless --control-socket /path/to/sonobus.sock
    sonobus --control-socket default           (with the normal window too)

`default` (or `--control-socket` with nothing after it) means
`$XDG_RUNTIME_DIR/sonobus-control.sock`, or `/tmp/sonobus-control-UID.sock`
when there is no `$XDG_RUNTIME_DIR`. `--control-socket=PATH` works too.

SonoBus prints `Control socket: PATH` on standard output once it listens.
With `--headless`, `--group` is no longer required when a control socket is
given. `--group`, `--username`, `--connectionserver`, `--group-password` and
`--load-setup` still work alongside it.

A headless SonoBus started this way quits cleanly on SIGTERM or SIGINT
(Ctrl+C), and on the `quit` command: it saves its settings (as the window
does when it closes) and removes the socket file.

## Who may connect

Only the user who started SonoBus:

- the socket file is created with mode 600 (the umask is 077 while it is
  made, so there is no moment when others could connect);
- every connection's user id is checked (SO_PEERCRED) and others are
  closed at once.

The socket path must be shorter than 108 bytes (a limit of Unix sockets).
If the path is already in use by a running SonoBus, the second one refuses
to start its socket (headless, it then exits with code 1). A socket file
left over by a SonoBus that has gone is replaced.

## The protocol

Line-delimited JSON, UTF-8. Each request is one JSON object on one line:

    {"id": 7, "cmd": "set_peer", "peer": "Alice", "muted": true}

Each reply is one line, with the same `id` and `cmd`, and `"ok": true`, or
`"ok": false` with an `"error"` in plain words:

    {"ok": true, "peer": {...}, "id": 7, "cmd": "set_peer"}
    {"ok": false, "error": "Nobody called \"Alise\" is in the group", "id": 8, "cmd": "set_peer"}

`id` is optional and can be any JSON value. Requests are carried out in the
order they arrive, on SonoBus's message thread (the same thread the normal
window uses).

Events are pushed to every connected client at any time, as lines with an
`"event"` key and no `id`. A client should read all lines and sort them by
`event` versus `id`. Right after connecting, a client gets:

    {"event": "hello", "program": "SonoBus", "version": "1.7.2", "protocol": 1}

A line longer than 256 KB closes the connection; a client that stops
reading is disconnected once 8 MB of output is waiting for it.

### People

People in the group are addressed with `"peer"`: either the `index` from
`peers` (a number) or their name (a string; an exact match first, then one
ignoring upper and lower case). Indexes change when people come and go;
names are better for anything kept.

## Commands

`help`
: The list of commands.

`status`
: `connected`, `connecting`, `group`, `username`, `server`,
  `connected_seconds`, `peer_count`, `mic_gain`, `mic_gain_db`,
  `mic_muted`, `input_muted`, `monitor_level`, `monitor_on`,
  `output_level`, `output_muted`, `default_buffer_ms`,
  `default_buffer_mode`, `metronome_on`, `metronome_tempo`, `recording`
  (and `record_seconds`), `sample_rate`, `block_size`, `audio_type`,
  `audio_device`, `version`, `control_socket`.

`connect`
: `server` ("host", "host:port" or "[ipv6]:port"; default
  aoo.sonobus.net:10998), `port` (optional), `group` (needed), `password`
  (the group password, optional), `username` (default: your full name),
  `public` (true for a public group). Disconnects first if connected. The
  reply only says it has started (`"pending": true`); the result comes as
  the events `connected` and then `group_joined`. If the name is already
  taken on that server, it tries "Name 2", "Name 3" and so on, with a
  `renamed` event each time (as the window does). With the normal window
  open, connecting goes through the window, so it shows what happens.

`disconnect`
: Leaves the group and the server.

`leave`
: Leaves the group but stays connected to the server.

`peers`
: `group`, and `peers`: a list, each with `index`, `name`, `connected`,
  `receiving`, `sending`, `gain`, `gain_db`, `heard_gain_db`, `muted`,
  `soloed`, `safety_muted`, `blocked_us`, `recording`, `channels`,
  `buffer_ms`, `buffer_mode`, `latency_ms` (the total round trip SonoBus
  shows), `ping_ms`, `jitter_ms`, `latency_estimated`, `level_db` (what is
  being received from them now, RMS), `packets_received`, `packets_dropped`.

`set_peer`
: `peer`, and any of: `gain` (0 to 2, 1 is unchanged) or `gain_db`
  (up to +6.02); `muted` (true: you stop hearing them, like the MUTE
  button; false: allowed and asked for audio again); `solo`;
  `buffer_mode` ("manual", "auto-increase", "auto", "initial-auto");
  `buffer_ms` (0 to 5000). Replies with the person's new line, as in
  `peers`.

  Note: SonoBus applies a person's level twice on the way to your
  speakers, so what you hear changes twice as many dB as the setting:
  `gain_db` -6 is heard 12 dB quieter. `heard_gain_db` says what is heard.
  This is how SonoBus's own window behaves too (it shows the setting); it
  is left as it is so that saved setups sound the same.

`set_mic`
: Your microphone (all input groups): `gain` (0 to 4) or `gain_db`;
  `muted` (the others do not hear you; the main microphone button);
  `input_muted` (your input is silenced completely, also for yourself
  and for recordings).

`set_monitor`
: Hearing yourself: `level` (0 to 1) and/or `on` (true or false; off
  remembers the level, on brings it back, or 1 if there was none).

`set_output`
: `level` (0 to 2, the main output level), `muted` (hear nobody).

`set_default_buffer`
: For people who join from now on: `mode` (as `buffer_mode` above) and
  `ms` (0 to 1000). With `"all": true` the mode (and `ms`, if given) is
  also applied to everyone already in the group.

`set_metronome`
: `on`, `tempo` (10 to 400), `level` (0 to 1), `send` (the others hear it).

`chat`
: `text`, and `to` (a name, for a private message; empty for everyone).
  Needs a group.

`chat_history`
: `count` (default 50): the last messages, sent and received, each with
  `type` ("self", "user" or "system"), `from`, `message`, `group`, `to`,
  `private`. At most 500 are kept, since this SonoBus started.

`record_start`
: `folder` (default: SonoBus's recording folder), `name` (default: the
  group and the time, as the window does), `format` ("flac", "wav" or
  "ogg"; default: SonoBus's own choice, normally FLAC), `what` ("mix",
  "self", "mix-minus-self", "individual", or a list of them; default:
  SonoBus's own choice, normally the mix). Replies with `file`.

`record_stop`
: Replies with `seconds`.

`save_setup` / `load_setup`
: `file`: the same setup file as "Save Setup" and "Load Setup" in the
  window (all settings and the audio device choice).

`save_state`
: Write SonoBus's settings and audio device choice to its settings file now
  (they are also written when it quits).

`audio`
: `type` (the audio system, "ALSA" or "JACK"), `input`, `output`,
  `running`, `sample_rate`, `buffer_size`, `input_channels`,
  `output_channels`, `input_latency`, `output_latency` (samples), and
  `types`: each audio system with its `inputs` and `outputs`.

`set_audio`
: Any of `type`, `input`, `output`, `sample_rate`, `buffer_size`. Opens the
  device and saves the choice; replies like `audio`, or with the error.

`levels`
: `input_db`, `send_db`, `output_db`, and `peers` with each one's
  `level_db`. RMS dBFS, -100 for silence.

`watch_levels`
: `interval_ms` (100 to 60000; 0 stops): from now on this client gets a
  `levels` event that often.

`quit`
: Answers, then quits a moment later, also with the normal window open
  (without asking; settings are saved as when the window is closed).

## Events

`hello`; `connected` (`ok`, `error`); `disconnected`; `login`;
`renamed` (`username`, `reason`); `group_joined` (`ok`, `group`,
`error`); `group_left`; `peer_pending` (`group`, `user`); `peer_joined`;
`peer_join_failed`; `peer_join_blocked` (also `address`, `port`);
`peer_left`; `peer_changed` (`what`); `peer_blocked` (`user`,
`blocked_us`); `chat` (as in `chat_history`); `error` (`message`);
`recording_started` (`file`); `recording_stopped` (`seconds`); `levels`
(only after `watch_levels`).

## An example session

    $ socat - UNIX-CONNECT:$XDG_RUNTIME_DIR/sonobus-control.sock
    {"event":"hello","program":"SonoBus","version":"1.7.2","protocol":1}
    {"cmd":"connect","server":"127.0.0.1:10998","group":"band","username":"Alice"}
    {"ok":true,"pending":true,"server":"127.0.0.1:10998","group":"band","username":"Alice",...}
    {"ok":true,"event":"connected"}
    {"ok":true,"group":"band","event":"group_joined"}
    {"group":"band","user":"Bob","event":"peer_joined"}
    {"cmd":"chat","text":"Hi Bob"}
    {"ok":true,"cmd":"chat"}

## Sound on Linux without the window (PipeWire)

A headless SonoBus uses the same audio systems as the window: ALSA and
JACK. Under PipeWire both work:

- ALSA, device "PipeWire Sound Server" (or "Default ALSA Output"), through
  PipeWire's ALSA plugin. SonoBus then follows the default microphone and
  speakers like any other program, and can be moved in a mixer
  (pavucontrol). Tested: 256-sample buffer, 768 samples of extra latency
  each way reported by the plugin.
- JACK, through PipeWire's JACK library: start SonoBus with
  `LD_LIBRARY_PATH=<pipewire's jack output>/lib` (what `pw-jack` does) and
  pick type "JACK"; the inputs and outputs are then PipeWire's nodes by
  name. Add `PIPEWIRE_LATENCY=256/48000` to ask for 256-sample blocks.
  Lower latency, but SonoBus is linked to the devices chosen, not to the
  default.

A SonoBus that has never been set up may start with no audio device
open (`"running": false` in `audio`); `set_audio` opens one and saves it.

## sonobus-aooserver

This fork also builds `sonobus-aooserver` (tools/aooserver), the AOO
connection server that is built into SonoBus, as a small program of its
own: `sonobus-aooserver -p 10998`. It lets a group meet through a server on
a local network or a private machine instead of aoo.sonobus.net; it only
introduces people to each other, the audio goes directly between them. It
listens on all addresses, TCP and UDP.

## Testing

The control socket was tested with two headless SonoBus instances and a
local sonobus-aooserver, in a private network namespace (loopback only) and
a private PipeWire with no sound cards: joining, chat both ways, a tone
played into one microphone and measured at the other's output (heard at
-11.9 dBFS, silent when muted, 6 dB down with the microphone at -6 dB),
recording, setups, leaving, and quitting by command and by SIGTERM. The
test scripts are not part of this repository.
