# DDSM motor viewer

## Standalone output

Run `./build/OpenKAI jsonCfg/DDSM_standalone.json` to use only the DDSM115
driver and serial port. This profile needs `BUILD_EXECUTABLE`, `WITH_ACTUATOR`
and `WITH_IO`. It starts sending **0 RPM** to ID 1 when `/dev/ttyACM0` opens.
There is no HTTP server, WebSocket client or viewer heartbeat.

Check the port, ID and target before launch. A nonzero target starts the motor
automatically. Set `mode` to 2 and `sTarget` in RPM for speed, or `mode` to 1
and `cTarget` in raw counts for current. Keep a physical power cutoff available.
Use Ctrl+C or SIGTERM for a normal shutdown. OpenKAI sends zero commands and
waits briefly for the serial writer. Loss of power or a broken link can prevent
delivery, and without replies the backend cannot confirm a stop.

For the same behavior with optional browser monitoring, set
`standaloneNoFeedback`, `bfSetPower` and `bfMove` to `true` in the `DDSM`
section of `jsonCfg/DDSM.json`. Connecting or leaving the viewer does not
interrupt that run. **Stop**, a fault, a conflicting mode or a serial disconnect
ends it. A new viewer-started move uses the ordinary command timeout again.
The viewer's checkbox never enables standalone startup.

## Viewer control

Run `./build/OpenKAI jsonCfg/DDSM.json` from the repository root, open
[the viewer](http://127.0.0.1:8080/viewer/w_DDSM/index.html) and click **Connect**.
The build needs `BUILD_EXECUTABLE`, `WITH_ACTUATOR`, `WITH_IO`, `USE_WSSERVER`,
`WITH_PROTOCOL` and `WITH_NET`. HTTP and the command socket listen on localhost.

The sample polls ID 1 at 115200 baud on `/dev/ttyACM0`. **Use ID** selects
an address in OpenKAI. With one motor on the bus, **Find ID** discovers its
address. **Write ID** programs the motor, once per power cycle. Check for
feedback at the new address before saving.

Select a mode, set a target and click **Enable output**, then **Run**.
**Stop** or Escape ends the test. Stopping a position move switches back to
speed mode. Output enable gates commands in software. The motor stays powered.
The viewer renews active moves every 100 ms. By default, output requires
fresh motor feedback and stops after one second without a valid reply.

## Output without feedback

For a secured DDSM115 with a working transmit path, check **Allow output
without feedback** before starting a speed or current test. Confirm the ID,
mode and target, then click **Enable output** and **Run**. This option resets
when the viewer disconnects. It is never saved in the launch file.

While feedback is missing, the driver repeats the mode before each target.
TX counts targets queued by OpenKAI. RX counts valid motor replies and all
received bytes. The graph continues to show the target, with gaps in the
measured trace. Only the motor can confirm its actual mode and motion.

Keep the power cutoff within reach. A missed mode command can change how the
motor interprets the target. A broken transmit path can prevent stopping.
Reported faults, a conflicting mode, a serial reconnect or a command timeout
(one second by default) end the run. Position control still requires feedback.

**Apply** updates the running settings. Disable output and use **Save config**
to write the applied settings to the launch file. The [DDSM115 protocol](https://www.waveshare.com/wiki/DDSM115)
uses RPM for speed and raw counts for current (±32767 for ±8 A) and
position (0–32767 for 0–360°). The temperature comes from idle queries.

## Commands

The shared WebSocket client sends JSON followed by `EOJ` to port 7890.
For example, `{"module":"DDSM","cmd":"setConfig","config":{"sTarget":5}}EOJ`.
Replies contain `bSuccess`, `status`, optional `error`, and the supplied
`requestId`. Settings use the same keys as the launch file.

- `getConfig`, `getStatus`, `setConfig` with a `config` patch, and `saveConfig`
- `setMode` with `mode` (1 current, 2 speed, 3 position), `power` and `move` with
  boolean `on`. A move can include `mode` and `target` together.
- `keepAlive`, `stop`, `brake` (speed), and `gotoOrigin` (position)
- `selectID` with `id`, `findID` with `singleMotor: true`, and `setID` with both fields

To allow missing feedback, include `"allowNoFeedback": true` on the individual
`setMode`, `power`, `move` and `brake` commands. The move setting applies until
that run ends. Keep sending `keepAlive` during the run. In `status`,
`serialOpen` tracks the linked `w_SerialPort`, `txReady` indicates output
availability with the opt-in, and `txActive` indicates an active target stream.
`connected` and `ready` still require valid motor replies.

Run `python3 test/Actuator/DDSMIntegration.py build/OpenKAI` to test the HTTP,
WebSocket and serial paths with a pseudo-terminal and a temporary launch file.
Run `python3 test/Actuator/DDSMStandalone.py build/OpenKAI` to test standalone
output and shutdown without any viewer modules or physical motor.
