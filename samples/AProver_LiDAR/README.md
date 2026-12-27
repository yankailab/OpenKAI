# AProver LiDAR lawnmower rover

Build the `AProver_LiDAR` sample with ArduPilot/MAVLink, Universe, OpenCV and
Scepter support enabled. From the repository root:

```sh
cmake -S . -B build -DBUILD_SAMPLES=ON -DWITH_NET=ON -DUSE_WSSERVER=ON \
  -DWITH_UI=ON -DWITH_VISION=ON -DUSE_OPENCV=ON -DUSE_SCEPTER_SDK=ON
cmake --build build --target AProver_LiDAR -j 4
build/samples/AProver_LiDAR/AProver_LiDAR samples/AProver_LiDAR/AProver_LiDAR.json
```

Set `udpAP.addrRemote`/`portRemote` to the rover's MAVLink endpoint before launch.
For a serial connection, enable `serialAP`, disable `udpAP`, and select the
serial streams in `apMavlink`.

## Configure, then operate

Replace `ROVER` below with the backend's hostname or IP address. Keep the same
backend process running through all three steps.

1. Open **http://ROVER:8082/** for the Scepter viewer. Click **Start**, leaving
   the camera module as `scepter` and command port as `7890`. Configure the
   sensor, keep depth capture and point-cloud output (`bDepth`, `bPCL`) enabled.
   For colored points, also keep `bPCLrgb` and color-to-depth alignment
   (`scTransformColorToDepth`, initialized by `btRGB` in the sample) enabled.
   Then click **Save config**. Saved settings update the
   `scepter` section of the original launch JSON.
2. Open **http://ROVER:8080/** for the selectable grid viewer and click **Start**.
   Click the grid config **Load** button to retrieve the current origin, root
   size, expiration durations, publication limit, maximum depth, and point-count
   threshold. Edit them as needed and click **Apply** to update the running grid,
   then **Save** to persist its settings. Durations use nanoseconds, matching the JSON keys
   in **Grid levels config**; **Grid levels show range** only filters the view.
   Pick the proximity volumes in front of the rover, then click **Apply** in the
   cell picker to update the running selection. Click **Save** to persist the
   grid settings and `octGridPCL.vSelectedCells` in the same JSON. **Clear** edits
   the local selection; Apply the empty selection to clear it on the backend.
   **Load** restores the running selections. The Transform panel also separates
   **Load**, **Apply**, and **Save**. Both viewers consume `scPC`, the
   Scepter point-cloud stream used for collision detection.
3. Open **http://ROVER:8081/AProver/aprover.html** to operate the rover. **Load**
   retrieves the saved geofence; otherwise tap at least three map points around
   the boundary in order, without crossing edges, and select **Set** to save it. **Start** starts auto mode once a valid fence and
   fresh position/heading telemetry are available. Hold a direction for manual
   movement; release stops after the button timeout. Tap **STOP** to enter
   standby. Cutter **ON/OFF** controls the cutter independently.

The command server accepts up to eight browser connections. `bReadAllClients`
routes commands from every connected page, and `wsMode: 3` broadcasts replies,
so both viewers can stay open while configuring the camera or grid.
Each viewer is served on its own stream port so
its existing host/port defaults work without changes to the shared viewer code.
When opening a viewer's `index.html` directly, enter port `8082` for Scepter or
`8080` for the grid before **Start**. Do not launch the viewers through the static
operation server on port `8081` unless you also change their stream port.

The sample's 48 saved selections use the [current octree ID layout](../../docs/3D/WebViewer3D.md#binary-protocol-version-8).
Bits 127–126 are reserved and zero, bits 125–6 hold the path and bits 5–0
hold the depth. The JSON strings encode the 16 bytes in little-endian order.

Both viewers use `dTexpire: 0` to retain the latest point cloud until the next
frame arrives, including during camera configuration or capture delays.
The octree rejects input points older than 500 ms (`dTexpirePCL`) and retains
observed cells for 1.5 seconds (`dTexpireCell`) to bridge Wi-Fi frame gaps while
displaying and picking occupied cells. This also retains obstacle occupancy for
up to 1.5 seconds after its last observation. Cells still expire when updates stop.

The Scepter settings use 5 FPS ToF capture and compressed BGR color at 640×480
to reduce traffic over Wi-Fi. `pclColorMaxAgeMs: 2000` lets fresh depth points
reuse the most recent aligned color for up to two seconds when color frames
drop. Color can lag moving objects during that interval; depth positions and
timestamps still come from the new depth frame. Expired color falls back to
white. Set `pclColorMaxAgeMs` to `0` to require color from the same capture.

## Motion and settings

Auto drives forward while the selected cells and predicted position are clear.
An obstacle causes a pivot until it clears. A fence encounter chooses the pivot
direction from the incoming heading and the reflected heading at the boundary.
A bumper contact reverses until released, then pivots by `bumperTurnDeg` from
the heading at release before resuming normal avoidance. An emergency button
press enters standby and switches the cutter off; releasing it returns to idle
manual mode with the cutter off. A new command is required to move or restart
the cutter. Auto also stops with the cutter off if its fence or
position/heading telemetry becomes invalid.

| Section/key | Meaning |
| --- | --- |
| `apRover.speedGo`, `steerTurn` | Forward/reverse and pivot magnitudes, greater than 0 and at most 1. |
| `apRover.octGridOccu` | Obstacle when any selected cell contains more than this number of points. |
| `apRover.bumperTurnDeg` | Signed heading offset after bumper release: positive right, negative left, within −180–180°. |
| `apRover.hdgToleranceDeg` | Heading tolerance for completing the bumper turn. |
| `apRover.tOutBtn` | Manual command timeout in nanoseconds; default 200 ms. The UI repeats held commands every 100 ms. |
| `apRover.tOutNav` | Maximum auto position/heading age in nanoseconds; default 2 s. |
| `apRover.bEmergencyActiveLow`, `bBumperActiveLow` | Set `true` when the input is LOW while pressed. This sample enables both; omitted settings retain HIGH-means-pressed behavior. |
| `apRover.apModeMove` | ArduRover driving mode; default 0 (MANUAL). The controller requests this mode and arming when moving. |
| `apRover.iRCsteer`, `iRCthrottle`, `iRCservo` | One-based MAVLink RC override channels. |
| `apRover.pwmM`, `pwmD` | Neutral PWM and command range. |
| `apRover.pwmServoON`, `pwmServoOFF` | Cutter channel PWM values. |
| `geoFence.estD` | Forward prediction distance in metres. |

The hardware reports the emergency input in `BUTTON_CHANGE.state` bit 0 and
the bumper in bit 1. ArduPilot sends raw electrical levels; its button-function
inversion option does not invert this telemetry. With this sample's pull-up
wiring, a cleared bit means pressed and a set bit means released. Both released
is state `3`; emergency pressed is state `2`. The polarity settings above map
these levels to logical button states. Button changes are logged with raw and
interpreted states; emergency rejection messages also show the raw state and
report age. Missing reports do not release a held emergency button.

Turning uses steering with neutral
throttle, matching the sample's skid-steer pivot behavior; the ArduRover motor
configuration must support it. `GLOBAL_POSITION_INT` supplies latitude,
longitude and heading; unknown headings cannot start or continue auto mode.
