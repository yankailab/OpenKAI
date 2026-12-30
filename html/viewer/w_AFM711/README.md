# AFM711 viewer

Launch `./build/OpenKAI jsonCfg/w_AFM711.json` from the repository root, then open
`http://127.0.0.1:8080/viewer/w_AFM711/index.html` and click Connect.

The launch sample connects to the CANET TCP server at `192.168.0.7:20001`.

Uses the shared OpenKAI viewer theme and `geometryViewer3D.js`. The bundled
Three.js files match the Livox2 viewer; see `vendor/LICENSE.three`.

The single WebSocket command contract is AFM711 `protocol: 1` on port 7890,
module `radar`. Draft edits stay in the browser until **Save to Sensor**.
There is no implicit save or automatic write retry. Region writes require
opting in to the three-region configuration. Sensor acknowledgments, stale
readback, incomplete scans and unconfirmed saves are shown separately.

Positions and relative-velocity lines use X forward, Y left, Z up; the supplied
CAN object protocol measures no elevation. Stale tracks clear automatically.

See [the driver guide](../../../docs/AFM711.md) for supported settings, protocol
limits, CANET setup and regression tests.
