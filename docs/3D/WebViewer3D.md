# Browser selectable octree grid viewer

`w_WebSelectableOctGrid` derives from `w_GeometryViewerBase` and reads points and lines from
the same copying `d_PCLFrame` and `d_LineFrame` DataObjects as `w_ImGuiSelectableOctGrid`, plus compact
`w_SelectableOctGridPCL::get(SELECTABLE_OCTGRID_CELLS*)` snapshots. The C++ process
serves the browser application and three independent binary WebSockets on one port. A separate
WebSocket connects JSON application commands to `w_JSONCmd`. Viewer-specific
assets, including a pinned three.js release, are in `html/viewer/w_SelectableOctGrid/`;
shared styles, scripts and the logo are in `html/common/`.
There is no browser-side installation, npm build, CDN, or separate web server.

The viewer and its `WebSelectableOctGridProtocol.h` header live in
`src/UI/Viewer/Web/`. The native viewer is `w_ImGuiSelectableOctGrid` in
`src/UI/Viewer/ImGUI/`.

`w_SelectableOctGridPCL` is an optional editor derived directly from `w_ModuleBase`.
Its `w_OctreeGridPCL` configuration key links a separately running grid instance.
The editor owns viewer snapshots, drawing settings and interaction commands.
`w_OctreeGridPCL` inherits geometry and cell lookup from `w_OctreeGridBase` and owns
point ingestion, occupancy, color averaging, expiry and `vSelectedCells`.
Applications call `getSelectedCells()` and `bSelectedOccupied()` on that backend.
The selection getter returns a copy protected by the grid mutex.

Launch with the editor, viewer and command transport enabled (`bON: true`) to
configure selections. After **Apply** and **Save**, set those optional instances
to `bON: false` in the launch JSON and restart. Keep `w_OctreeGridPCL` and its
point-cloud inputs enabled. Counting and selected-cell occupancy then run without
allocating editor snapshots or starting viewer threads and servers. For the sample,
keep `octGridPCL` enabled and disable `octGrid`, `viewer`, `jsonCmd` and `wsServer`
when their interfaces are no longer needed; also disable other unused viewers or
HTTP servers. Retain any command services needed by the rest of your application.
`bON` is a launch-time switch; saving selections does not toggle it automatically.
The backend and viewers require version 8 of the binary protocol.

## Build and run

Add `-DWITH_UNIVERSE=ON` to your existing CMake configuration. A minimal build is:

```bash
cmake -S . -B build-web -DWITH_UNIVERSE=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-web -j4
./build-web/OpenKAI jsonCfg/WebViewer3D.json
```

`WITH_UNIVERSE` includes the browser viewer and requires Boost headers version 1.70
or later in addition to OpenKAI's normal build dependencies. Beast and Asio are
compiled from headers;
no Boost runtime library, wsServer, Open3D, ImGui, or desktop GL backend is needed
for streaming. The current sample uses `w_Scepter` camera geometry and octree
cells; enable its camera build dependencies when running that configuration.
The optional `w_PCLFile` source can load `data/PointCloud/StanfordBunny/bun000.ply`.
Run from the repository root so relative data paths resolve.

Open `html/viewer/w_SelectableOctGrid/index.html` directly in the browser, enter the backend IP
and port (default `8080`), and click **Start**. The local launcher navigates to
the C++ server and automatically connects. Alternatively, visit
`http://BACKEND_IP:8080/` and click **Start** there. **Start** opens the three geometry sockets
and the command socket independently; **Stop** closes all four. The Commands section
under Objects has its own Connect/Disconnect buttons and a read-only `cmdState`
console. A command connection failure leaves geometry streaming active.

The launcher redirects because browsers restrict ES modules loaded from
`file://`; the renderer and all imports run from the backend's HTTP origin.
See the [three.js installation guide](https://threejs.org/manual/en/installation.html).

CMake copies the frontend next to the executable as `html/viewer/w_SelectableOctGrid/` after
building and installs it under `bin/html/viewer/w_SelectableOctGrid/`, with `html/common/`
alongside the viewer tree in both cases. The backend mounts shared assets at `/common/`.
By default the viewer
looks in the working directory and then beside the executable on Linux. Set
`webRoot` explicitly for other deployment layouts. Copy the complete frontend
directory and preserve its `../../common/` path when deploying offline.

## JSON command connection

The command port defaults to `7890` and uses the IP/host entered in the page.
Change it in the Commands panel before connecting. The local HTML launcher
preserves this port when navigating to the C++ server; `?cmdPort=7890` can also be
used in a hosted page URL. Command Connect/Disconnect affects only that socket.
After an unexpected command disconnect, use Connect to reconnect; commands are
never queued or replayed automatically.

For the `w_JSONCmd` backend, enable `WITH_IO`, `USE_WSSERVER`,
and `WITH_PROTOCOL` in addition to your application's build options.
`jsonCfg/WebViewer3D.json` includes the `wsCmdServer`, `jsonCmd`,
`wsCmdServer_tx` and `wsCmdServer_rx` blocks; copy those blocks into your own
application configuration when adding commands to another viewer.

The configuration defines `w_WebSocketServer` on port 7890 in text mode
(`wsMode: 2`) and `w_JSONCmd` linked through two `d_BytePacketStream` data objects.
The server's `d_BytePacketStreamOut` connects to `w_JSONCmd`'s `d_BytePacketStreamIn`;
replies use the reverse connection. Extend `jsonCmd.vBASE` with the names of
modules that should receive commands. `w_JSONCmd` dispatches using the JSON
`module` field and calls that module's `jsonCmd(const json &, void *)` method.
The module implements its own commands and can reply through `w_JSONBase::sendJson()`.
The command configuration allows one command client because the existing server's
configured byte streams target client 0; geometry streaming retains its own
independent multi-client support.

The `jsonCmd` method and `w_JSONCmd` class names do not change the command
envelope, `EOJ` framing, or independent geometry streaming protocol.

The classic-script API is intentionally small and reusable:

```javascript
wsInit(); // Connect using the page's host and command port.
wsSendCmd({ cmd: 'test', module: 'tester', v: 0 });
wsStop(); // Disconnect the command socket only.
```

`wsSocket`, `strEOJ`, `wsInit()` and `cmdHandler(event)` retain the existing scheme.
`wsSendCmd()` serializes an object with the `EOJ` suffix expected by
`w_JSONBase::recvJson()`. That literal delimiter cannot appear in command strings.
Default replies are JSON without a delimiter (`msgFinishSend: ""`); the handler
also accepts an optional trailing EOJ. It assembles replies split across the
512-byte WebSocket messages, then dispatches to `handleCmd(jCmd)` in
`js/wsCmdHandler.js`. Add page-specific reply handling there. Heartbeats
(`{"cmd":"hb"}`), replies and connection messages appear in `cmdState`.
Reply buffering is capped at 8 MiB of text and console history at 16 KiB.
All content is displayed as text, including malformed replies.

## Configuration

### Grid config

The **Grid config** form below **Point scale** sets the root center and full
root cell size in metres. **Grid levels config** and **Occupancy smoothing** edit
the following parameters. `dTexpireCell`, `dTexpirePCL`, `nMaxLevel`, `nWfilMed`
and `nWfilAvr` belong to the linked `w_OctreeGridPCL`; `nMaxCells` and `nPminBuild`
belong to the editor:

| Parameter | Meaning and accepted range |
| --- | --- |
| `dTexpireCell` | Cell expiration in nanoseconds, 0–18446744073709551615; 0 disables expiration. |
| `dTexpirePCL` | Maximum input point age in nanoseconds, with the same range and zero behavior. |
| `nMaxCells` | Maximum published cells, 0–2147483647. The viewer's separate `nC` cap still applies. |
| `nMaxLevel` | Maximum octree depth, 0–40; 0 means the root only. |
| `nPminBuild` | Exclusive filtered point-count threshold, 0–2147483647; 1 requires a filtered count of at least two. |
| `nWfilMed` | Median window in backend grid updates, 1–2147483647; default 1 passes the count through. |
| `nWfilAvr` | Average window after the median, in backend grid updates, 1–2147483647; default 1 passes the count through. |

The form loads the current settings when the grid and command socket connect.
When multiple grids are present, choose a source to configure. Incoming stream
headers never overwrite edits. **Load**, to the left of **Apply** and **Save**, reloads the
selected source's current runtime values without changing occupancy or saving:

```json
{"cmd":"getGridConfig","module":"octGrid","requestId":"grid-client-1"}
```

**Apply** validates and changes every running field together, without modifying
the bound JSON or launch file. It sends one complete request to the selected module:

```json
{
  "cmd": "setGridConfig",
  "module": "octGrid",
  "requestId": "grid-client-2",
  "vPorigin": ["0", "0", "0"],
  "vRootCellSize": ["5", "5", "5"],
  "dTexpireCell": "1500000000",
  "dTexpirePCL": "500000000",
  "nMaxCells": "18333",
  "nMaxLevel": "5",
  "nPminBuild": "100",
  "nWfilMed": "3",
  "nWfilAvr": "2"
}
```

All values use decimal strings in commands and replies, including the seven
integer parameters, so uint64 expiration durations survive browser round trips
exactly. Saved JSON uses numeric values. Only this complete request format is
accepted; requests or replies missing either filter window are rejected. Coordinates must be finite
float32 values and sizes must be positive. All fields are validated before any
changes. Root or maximum-depth changes clear old occupancy, publish an empty
snapshot with the new header, and rebuild from point sources on subsequent
updates. Changing either filter window resets both histories for retained cells
and seeds the new filters with their current raw point counts, preserving points,
colors and selections. This also makes switching to 1/1 take effect immediately.
Applying unchanged windows or loading settings does not advance the filters.
Changes are synchronized with the grid worker.

Backend selections are remapped to preserve their world-space volume, using the
same clipping and bounded boundary refinement as the browser picker. The browser
remaps its own selections when the new stream header arrives. Successful Load
and Apply replies contain the same `cmd`, `module`, and `requestId`,
`bSuccess: true`, and all nine current settings in the flat format above.
The browser accepts only the reply matching its pending request. Invalid
requests return `bSuccess: false` with an `error` and leave settings unchanged.
**Save** separately persists the selected grid's current running settings and
selections to its original launch file:

```json
{"cmd":"saveConfig","module":"octGrid","requestId":"grid-client-3"}
```

Its reply contains `cmd`, `module`, `requestId`, and `bSuccess`; failures also
include `error`. Save does not apply form fields, change runtime state, or replace
draft edits. Apply edits before saving. The launch file must be writable; a save
failure leaves the applied state running. Both grid panels save the whole grid
module so persisted selections always match their root and depth.

### Transform

The **Transform** panel uses the existing `w_TransformRigid` commands:
**Load** calls `getConfig`, **Apply** calls `setConfig` with the complete `vT`
and `vAngle` arrays, and **Save** calls `saveConfig`. Translation is shown in
metres and angles in degrees; the command sends angles in radians. Apply only
changes the running pose. Save persists its current translation and quaternion
in the original launch JSON without applying or replacing draft form values.
Replies are matched by `cmd`, `module`, and `requestId`, and failures are shown
in the panel. The target instance must appear in the command module's `vBASE`.

### Grid drawing mode

The **Wire-frame / Solid** switch beneath Grid changes occupied-cell drawing
immediately. Wire-frame is the default. Solid uses unlit filled box faces with
each cell's RGBA color and alpha multiplied by object opacity. Both modes use
instancing and the same level range. The mode persists through stream updates
and reconnects; selected cells keep their red wire outlines in either mode.

Transparent solid cells are sorted by camera depth when the geometry or camera
changes. Sorting entire boxes approximates blending; nested or intersecting
surfaces can still show overlap artifacts. A narrow level range reduces both
overlap and rendering cost. Opaque boxes use depth writes. The stream remains
20 bytes per cell in either mode.

### Grid level range

The **Grid levels show range** Min and Max sliders select an inclusive
range from 0 to 40. The default is 0–40. Changes apply immediately to occupied
cells in every grid and persist through stream updates and reconnects. Moving
one endpoint past the other moves the other endpoint to keep a valid interval.
Cells outside the interval are omitted from drawing and picking. Selected red
boxes remain visible and can still be deselected, regardless of their level.
These display controls do not change the backend's `nMaxLevel` or saved settings.

### Grid cell picker

The **Grid cell picker** panel below the camera controls shows the picked-cell
count and **Load** / **Clear** / **Apply** / **Save** buttons. Left-click a cell's volume to toggle its
selection. If the ray crosses several cells, the deepest ID wins; equal-depth
hits use the nearest cell. Camera drags and multi-touch gestures do not select.
Selected cells appear as red wire boxes over the scene. Hidden grid objects are
not pickable.

Selections are independent of streamed occupancy. They remain visible and can
be deselected after a cell expires or a source disappears, including across
stream reconnects during the lifetime of the page. **Fit scene** includes visible
retained selections. **Clear** removes local selections; it takes **Apply** to
clear the running backend selection and **Save** to persist that empty state.

When a source's root center, root size, or maximum depth changes, selections are
remapped by their old world-space volume, allowing a selection to split into
multiple new IDs. Volumes outside the new root are clipped. Fully covered
subtrees are represented by a single cell. Boundary cells are refined to the
new maximum depth and retained if they overlap the old selection, giving the
smallest representable cover of the selected volume. A coarser new grid can
expand the covered volume, but does not erase an in-bounds selection. Remapping
has a 100,000-node work budget to keep very deep boundary cases responsive;
remaining boundary cells cover the volume at a coarser depth.

**Apply** is enabled when grid sources and the independent command socket are
connected, including when the local selection is empty. It calls `wsSendCmd()` once per grid source,
so grids with different root headers never share an ambiguous ID list. The JSON
command received by `w_SelectableOctGridPCL::jsonCmd()` through `w_JSONCmd` is:

```json
{
  "cmd": "setCellSelection",
  "module": "octGrid",
  "requestId": "picker-client-1",
  "vPorigin": ["0", "0", "0"],
  "vRootCellSize": ["2", "2", "2"],
  "nMaxLevel": 40,
  "cellIDs": ["00000000000000000000000000000000"]
}
```

Each ID is exactly 32 lowercase ASCII hexadecimal characters, encoding the 16
bytes in stream order (least-significant byte first). It is **not** a hex dump
of a single big-endian integer. The example selects the root cell. Header
coordinates and full root extents are arrays of ordinary ASCII decimal strings
in metres, using locale-independent formatting. There are no color fields.
`wsSendCmd()` adds the normal `EOJ` terminator. A successful send means the command
was submitted to the socket. The backend replies with the same `cmd`, `module`,
and `requestId`, `bSuccess: true`, and the current selection after replacing
`w_OctreeGridPCL::m_vSelectedCells`. Apply leaves the bound JSON and launch file untouched.
It decodes the decimal header strings back to float32 and requires the root
origin, size and numeric `nMaxLevel` to match the current grid; a missing, malformed or different
header returns `bSuccess: false`, leaving the previous selection intact. Invalid
ID lists also return false without changing the selection. IDs must be
canonical and within the grid's maximum level, but need not remain occupied.
An empty ID array with a matching header clears the backend selection.

**Load** is enabled when the command socket is connected and a grid header has
arrived, even if the grid has no occupied or selected cells. It calls `wsSendCmd()`
once per known grid module:

```json
{"cmd":"getCellSelection","module":"octGrid","requestId":"picker-client-2"}
```

The backend snapshots its current root and `m_vSelectedCells` and replies:

```json
{
  "cmd": "getCellSelection",
  "module": "octGrid",
  "requestId": "picker-client-2",
  "bSuccess": true,
  "tStamp": "123456789000",
  "nMaxLevel": 40,
  "vPorigin": ["0", "0", "0"],
  "vRootCellSize": ["2", "2", "2"],
  "cellIDs": ["00000000000000000000000000000000"]
}
```

`wsCmdHandler.js::handleCmd()` routes this reply to the picker. Only a matching
pending request is accepted. Valid IDs replace that module's local selection,
ignoring duplicates; an empty reply clears it. `nMaxLevel` is required and must
be an integer from 0 to 40. The reply's `tStamp` is the snapshot's monotonic
nanosecond time as a decimal string. Older stream frames cannot overwrite that
selection's root header. If the current stream is newer than the reply and has
a different header, the same volume-remapping rules above apply once. Invalid replies leave the
selection unchanged. Loaded cells retain red outlines even when unoccupied or
outside the displayed level range.

The latest selection commands are `getCellSelection` and `setCellSelection`.
Removed command names are rejected; there are no aliases or protocol fallbacks.

### Saving selected cells

The picker's **Save** sends `saveConfig` once per connected grid source and waits
for correlated acknowledgements. It saves only the running selections; local
picks and Clear remain unapplied until **Apply**. `w_SelectableOctGridPCL::saveConfig(true)`
writes grid settings and selected IDs into the linked `w_OctreeGridPCL` instance,
and drawing settings into the editor instance:

```json
{
  "octGridPCL": {
    "class": "w_OctreeGridPCL",
    "bON": true,
    "vPorigin": [0, 0, 0],
    "vRootCellSize": [2, 2, 2],
    "nMaxLevel": 4,
    "d_PCLFrameVectorIn": ["points"],
    "vSelectedCells": ["00000000000000000000000000000000"]
  },
  "octGrid": {
    "class": "w_SelectableOctGridPCL",
    "bON": true,
    "w_OctreeGridPCL": "octGridPCL",
    "nMaxCells": 8333,
    "nPminBuild": 1
  }
}
```

The module uses numeric coordinate arrays and the same exact hexadecimal ID byte
order as picker commands. `saveConfig(true)` updates `vPorigin`, `vRootCellSize` and
`vSelectedCells` directly in the bound backend object, preserving its other fields
and unrelated modules in the original launch JSON file. `w_OctreeGridPCL::loadConfig()` reads
those values on the next launch.

Saved IDs use the [version 8 cell layout](#binary-protocol-version-8).
The low six bits of the first byte give the depth. For example,
`01000000000000000000000000000038` selects child 7 at depth 1 (the positive half
of all three axes). The root is `00000000000000000000000000000000`.
Saved selections must already use this layout. The loader performs no conversion.

Only the `saveConfig` command writes the JSON; applying settings or selections
does not change its bound configuration. File write failures are reported to the browser. The launch JSON
file must be writable. After reopening the page, **Load** retrieves the backend's
current selection without rereading a file or changing its root or occupancy.

Initialization validates cell IDs against the configured root and `nMaxLevel`.
Invalid IDs cause initialization to fail. An absent or empty `vSelectedCells`
array starts with an empty selection. File write failures return false.

### Viewer sources

Configure two separate source arrays. `vGeometry` entries retain independent
`d_PCLFrame*` and/or `d_LineFrame*` data streams; `vSelectableOctGrid` entries retain `w_SelectableOctGridPCL*`
for cell snapshots. Both viewers use the same source parser and settings:

```json
{
  "viewer": {
    "class": "w_WebSelectableOctGrid",
    "thread": { "fps": 30 },
    "host": "0.0.0.0",
    "port": 8080,
    "nPbuf": 200000,
    "nLbuf": 100000,
    "nCbuf": 100000,
    "vCamEye": [0, -8, 4],
    "vCamLookAt": [0, 0, 0],
    "vCamUp": [0, 0, 1],
    "vGeometry": [
      { "d_PCLFrameIn": "points", "nP": 200000, "nL": 0, "matPointSize": 2 },
      { "d_LineFrameIn": "lines", "nP": 0, "nL": 100000, "matCol": [0.3, 0.8, 1] }
    ],
    "vSelectableOctGrid": [
      { "w_SelectableOctGridPCL": "octGrid", "nC": 100000, "matCol": [1, 1, 1, 0.5] }
    ]
  }
}
```

Each source appears once. Wrong provider types, duplicate names, unsupported
entry settings, and missing DataObjects or grid modules fail linking. Explicitly
disabled grid modules are skipped. An optional `name` gives a geometry source its
display label. Declare the named streams and connect producers to them as shown
in [the DataObject migration guide](../DataStreamGeometry.md).
Per-source limits are capped by the viewer's corresponding rendering
limit; zero disables that output. A zero cell limit still publishes its root header.
Point output takes the first `min(nPbuf, nP)` valid points in physical storage
order. A retained LiDAR ring is not reordered by capture time, so the cap does
not select its newest points. A spatially ordered PLY can look cropped when
this cap is too small. To display an entire file, set
both the viewer `nPbuf` and its `vGeometry[].nP` to at least the PLY vertex count.
For example, a 6,231,958-point cloud needs about 89.2 MiB for XYZ/RGB output;
`nPbuf: 9000000` with a matching file-source `nP` accommodates it. The combined
configured caps of all visible sources must still fit the frame limit.
The removed `vReferenceFrame`, viewer `vGeometryBase`, `geometry`, and
`_TransformBase` entry aliases are rejected. Per-source caps use `nP`, `nL`,
and `nC`, with no `nPbuf`/`nLbuf`/`nCbuf` entry aliases.

An `w_OctreeGridPCL` does not publish viewer snapshots; link an optional
`w_SelectableOctGridPCL` editor to it. The backend's `d_PCLFrameVectorIn` input list names
the point-cloud DataObjects it consumes.

| Setting | Default | Meaning |
| --- | --- | --- |
| `host`, `port` | `0.0.0.0`, `8080` | HTTP and WebSocket bind address and shared port |
| `webRoot` | `html/viewer/w_SelectableOctGrid` | Directory of browser resources |
| `nClientMax` | `8` | Maximum clients per geometry endpoint, configurable from 1 to 64 |
| `thread.FPS` | framework default | Maximum geometry collection/publication rate |
| `nCbuf` | `100000` | Maximum occupied cells collected per grid source |
| `vSelectableOctGrid[].nC` | `nCbuf` | Per-grid cell limit; zero sends an empty grid |
| `nPbuf`, `nLbuf` | `200000`, `100000` | Rendering caps per source; zero disables collection of that type |
| `dTexpire` | `0` | Maximum geometry age in nanoseconds; zero disables expiry |
| `bAutoBound`, `bShowGrid` | `true`, `true` | Fit the first nonempty frame of each type; show reference grid |
| `vBgCol` | `[0.035,0.045,0.065,1]` | Background color |
| `vGeometry[].nP`, `.nL` | rendering caps | Per-object limits; zero omits that primitive type |
| `matPointSize`, `matCol` | `2`, `[1,1,1,1]` | Point size in pixels, fallback RGB; fourth component controls cell opacity only |
| `bVisible` | `true` | Exclude an object from streaming when false |

Camera configuration uses the base keys `camProjType` (0 perspective, 1
orthographic), `camFov`, `vCamNF`, `vCamLR`, `vCamBT`, `vCamEye`, `vCamLookAt`, and
`vCamUp`. It is sent when a browser connects. Camera movement, reset, visibility,
grid, and point scale are local to each browser. Automatic fitting runs once
on the first nonempty frame of each type after Start, fitting the union of available
geometry. Individual stream reconnects preserve the camera. **Fit scene** can be
used subsequently.

World-origin pointers mark `(0, 0, 0)` with an O label and three arrows, each
exactly 1 metre long: X in red, Y in green, and Z in blue. They remain visible
when the reference grid is hidden and stay fixed to the world coordinate axes.

Positions are float32. Point and line colors are normalized RGB8 and render
opaque; black source colors use the material RGB fallback, matching the ImGui
viewer. PLY alpha is ignored, including the alpha byte in packed `rgba` colors.
Zero timestamps, expired geometry, and nonfinite positions are omitted, including
unused slots in a LiDAR ring snapshot. `dTexpire` compares capture timestamps
with the backend's monotonic clock; leave it at zero when a sensor uses a
different capture clock. Buffer retention remains controlled by the DataObject's
`nBuf`, independently of viewer expiry and rendering caps.
Lines use native WebGL line segments at one pixel wide; thick-line materials
are not implemented. Grid cells retain RGBA8 (including black), with per-cell
alpha multiplied by cell object opacity (`matCol[3]`). Alpha 0 is invisible,
1 is opaque, and intermediate values blend with the scene. Their boxes use
shared wire/solid geometry and one GPU instance per cell.

## Structure and streaming behavior

| File | Responsibility |
| --- | --- |
| `src/Net/HttpServer.*` | Static HTTP files, MIME types, request deadlines, path containment, WebSocket upgrade hook |
| `src/IO/WebSocketStream.*` | Asynchronous WebSocket sessions, shared snapshots, bounded delivery, lifecycle |
| `src/UI/Viewer/Web/WebSelectableOctGridProtocol.h` | Versioned little-endian binary encoding |
| `src/UI/Viewer/SelectableOctGridSources.*` | Shared source configuration and separate typed geometry/grid lists |
| `src/UI/Viewer/Web/w_WebSelectableOctGrid.*` | Framework configuration, collection, filtering and snapshot publication |
| `html/common/js/viewerLauncher.js` | Local-file launcher and endpoint validation |
| `html/common/js/geometryConnection.js` | Geometry connection, protocol greeting, automatic reconnect and stream acknowledgements |
| `html/common/js/wsCmdBase.js` | Independent JSON command socket, sending and console status |
| `html/viewer/w_SelectableOctGrid/js/wsCmdHandler.js` | Reply buffering and page-specific JSON command handlers |
| `html/viewer/w_SelectableOctGrid/js/gridConfigControls.js` | Grid source selection, exact config values, separate Load/Apply/Save requests |
| `html/viewer/w_SelectableOctGrid/js/gridPickerControls.js` | Selection Load/Clear/Apply/Save, correlated acknowledgements and failure handling |
| `html/viewer/w_SelectableOctGrid/js/transformControls.js` | Transform form, degree/radian conversion and separate Load/Apply/Save requests |
| `html/viewer/w_SelectableOctGrid/js/protocol.js` | Frame validation and typed-array views |
| `html/viewer/w_SelectableOctGrid/js/viewer3D.js` | Three.js scene, GPU buffers, camera and rendering |
| `html/viewer/w_SelectableOctGrid/js/gridCellPicker.js` | Click picking, persistent red selections and command payloads |
| `html/viewer/w_SelectableOctGrid/js/gridSelection.js` | Exact ID encoding and volume remapping between root headers |
| `html/viewer/w_SelectableOctGrid/js/main.js` | UI, animation loop and render acknowledgements |

HTTP and WebSocket IO run on one asynchronous worker. Geometry collection runs
on a separate owned thread, stopped and joined before its resources are released.
The network thread never calls geometry providers. Point and line readers poll
`getTstamp()` and copy changed payloads with `get(records)`. Each source is
encoded when its timestamp changes or visible records expire. The viewer keeps
its own copied records for expiry checks. Empty publications with changed
timestamps clear that source; repeated timestamps are indistinguishable.
Grids retain their synchronized cell API.

Geometry uses three endpoints on the HTTP port:

| Endpoint | Binary contents |
| --- | --- |
| `/stream/points` | Point positions and RGB8 |
| `/stream/lines` | Line endpoints and RGB8 |
| `/stream/cells` | Octree root headers and 20-byte cell records |

Each endpoint owns its latest snapshot, sequence counter, buffer pool and clients.
The frontend owns a separate connection, pending frame and reconnect timer per
type. All three update the same scene and canvas. Geometry sources can contribute
points and lines; selectable grids contribute cells. Object IDs are consistent
across connections. A failed,
missing, or empty stream does not prevent the other types from drawing. Stream
status is shown separately when their connection states differ.

Each connection receives a JSON `hello` with `version: 8`, its `stream` name
(`points`, `lines`, or `cells`), all object names and camera settings. Any type's
hello can initialize the page; later greetings do not reset the scene or camera.
Each object also has a `selectableGrid` boolean, true for `w_SelectableOctGridPCL`
sources. The browser enables picking and routes grid commands only to those sources.
The client sends `start` to subscribe. One complete snapshot of that type is then
sent; the browser sends `next` on that same socket after uploading and rendering
it. Each socket has its own credit, so withholding point ACKs does not block cell
or line delivery. While a browser is busy, the backend replaces the latest
snapshot and discards intermediate versions. There is no growing FIFO of old
frames. Each socket has at most one active write; clients of the same type share
immutable frame storage. `pause` disables that socket's delivery; `start` resumes
it. Beast handles WebSocket framing, ping/pong and close.

Collection of a type is skipped when its endpoint has no clients. Scratch vectors,
snapshot buffers and browser GPU arrays are reused. Position/color sections
decode as views into the received ArrayBuffer; the renderer copies them into
reusable GPU upload arrays and updates only occupied ranges. Empty objects clear
that type's geometry; absent objects clear that component. A disconnect clears
only its type. The geometry source's other component and retained grid selections remain.
The browser allocates point/line objects for geometry sources and box instances
for grid sources. It rejects a stream whose type conflicts with its source.
Resources are released when the source's last stream disappears; source visibility
and selected grid cells survive reconnects.
Each type's configured worst-case snapshot is limited to 256 MiB; the viewer supports
1024 sources. The byte lengths below apply independently to each stream.

For a cells-only viewer, set `nPbuf` and `nLbuf` to zero and include the grid source:

```json
"nPbuf": 0,
"nLbuf": 0,
"nCbuf": 100000,
"vSelectableOctGrid": [{ "w_SelectableOctGridPCL": "octGrid", "nC": 100000 }]
```

The point/line endpoints then send empty snapshots. The grid can still consume
point data from its own sources; these viewer limits affect only output.

Geometry transport uses `WebSocketStream` under `src/IO`, independently of
the command socket and the `USE_WSSERVER` option.

The embedded server provides plain HTTP/WS for local or trusted-network use. It
does not implement TLS or authentication. To expose it through HTTPS, use a TLS
endpoint that also forwards `/stream/points`, `/stream/lines` and `/stream/cells`
WebSocket upgrades. The browser selects
`wss://` when the page is served over HTTPS.

## Binary protocol, version 8

All integers and IEEE float32 values are little-endian. Each WebSocket binary
message contains one complete snapshot of exactly one geometry type. An empty
stream is a 32-byte frame with an object count of zero. Reserved fields are zero.

| Frame header offset | Type | Value |
| --- | --- | --- |
| 0 | uint32 | `0x38443357` (`W3D8`) |
| 4 | uint32 | Version `8` |
| 8 | uint32 | Type: 1 points, 2 lines, 3 cells; must match the endpoint |
| 12 | uint32 | Sequence number for this stream, wraps at 2^32 |
| 16 | uint32 | Object count |
| 20 | uint32 | Entire message length in bytes |
| 24 | uint64 | Backend monotonic-clock timestamp in nanoseconds |

Each object starts with a 40-byte header:

| Object header offset | Type | Value |
| --- | --- | --- |
| 0 | uint32 | Source object ID, shared across the three streams |
| 4 | uint32 | Record count N for this geometry type |
| 8, 12 | float32 × 2 | Point size (1 for lines/cells), cell opacity (must be 1 for points/lines) |
| 16 | float32 × 6 | Axis-aligned bounds: min XYZ, max XYZ |

The payload immediately follows the object header:

- **Points:** XYZ float32 (`12N` bytes), then RGB8 (`3N` bytes).
- **Lines:** endpoint XYZ float32 (`24N` bytes, A then B), then endpoint RGB8
  (`6N` bytes, A then B).
- Point/line payloads end with 0–3 zero padding bytes to reach a four-byte
  boundary. Padding is per object, not per vertex, including the last object.
- **Cells:** the 40-byte grid header below, then N interleaved 20-byte cell records.
  The grid header is always present, including when N is zero, so an empty grid
  can update its root information and remap retained selections.

There are no mixed-type object sections, flags or optional geometry headers.
All sections and subsequent object headers remain four-byte aligned.

| Grid header offset | Type | Value |
| --- | --- | --- |
| 0 | float32 × 3 | Root cell center XYZ (`vPorigin`) |
| 12 | float32 × 3 | Full root cell extents XYZ (`vRootCellSize`) |
| 24 | uint32 | Maximum depth, 0–40 |
| 28 | uint32 | Reserved |
| 32 | uint64 | Grid snapshot publication timestamp in nanoseconds |

Next come C interleaved records: 16 ID bytes, three RGB8 bytes, and one alpha byte
(0–255). The ID is little-endian, low 64-bit word first. Its layout from most
to least significant bit is:

| ID bits | Meaning |
| --- | --- |
| 127–126 | Reserved, zero |
| 125–6 | Forty three-bit child indices, levels 0–39 |
| 5–0 | Cell depth, 0–40 |

The path and depth follow [UGLID's bit layout](https://github.com/yankailab/uglid#how-the-128-bits-fit-together).
OpenKAI keeps the two high bits zero and uses its configured local grid.
Read the depth with `id & 63` and the child at level `L` with
`(id >> (123 - 3 * L)) & 7`. The first child occupies bits 125–123 and the
last occupies bits 8–6. Only the first `depth` indices are used. All remaining
path bits are zero, so the root has ID zero. A child index uses X/Y/Z masks
4/2/1, with a set bit choosing the positive half of that axis.

Each cell costs exactly **20 bytes**. Cell records and sections are four-byte
aligned without padding.

Only version 8 is supported, with an exact version match required for both
the JSON greeting and binary frames. There is no protocol negotiation or
conversion. Update the backend and browser assets together, including point/line
viewers that share this protocol.
Point and line payloads use 15 and 30 bytes per record respectively, plus
per-object alignment padding. Full snapshots preserve reconnect and object
removal behavior. Picker commands send 16-byte IDs as hexadecimal strings.

## Occupied cell interface

`w_SelectableOctGridPCL::get(SELECTABLE_OCTGRID_CELLS*, tExpire, nMaxCells)` copies one coherent header
and its occupied cell records. It includes occupied ancestors, as the previous
wireframe did, in root-first traversal order. `nMaxCells` in the editor config sets
the publication cap (default 8333). The old `nMaxLines` setting is rejected. The viewers have independent `nCbuf` and per-object `nC` caps.
`w_OctreeGridBase` inherits from `w_ModuleBase` and owns `vPorigin`, `vRootCellSize`
and `nMaxLevel`, including their validation and load/save behavior. Input point
positions must already be in the grid's local coordinate system.
`w_OctreeGridPCL` consumes
point-cloud DataObjects through its `d_PCLFrameVectorIn` input list; `w_SelectableOctGridPCL` publishes
only cell IDs, colors, and the root header. Viewers construct the boxes.

`OCTGRID_CELL<T>` directly owns its UUID, `getLevel()`, typed parent/child
hierarchy and optional payload. Child IDs are assigned when nodes are created.
Base-class lookup accepts and returns `OCTGRID_CELL<T>*`, including cells without
payloads. `w_OctreeGridPCL::getCell(...)` and `addCellPoint(...)` return
`OCTGRID_CELL<OCTGRID_CELL_PCL>*`; callers read point count, color and timestamp
through `getT()`. Check that payload before testing occupancy. Clearing payloads
preserves cell identity; expiry can prune empty descendants while retaining the root.

Other grid modules can derive from `w_OctreeGridBase`, own an `OCTGRID_CELL<T>`
root, and reuse `getCell(root, id)`, `getCell(root, position, depth)` and the
protected `visitCells(...)` traversal without depending on point-cloud data.
Both lookup overloads and traversal have template definitions in
`w_OctreeGridBase.h`.
New payload types require no explicit template instantiations. Visitors accept
`OCTGRID_CELL<T>*` directly and return `true` to continue or `false` to stop.
A visitor that simply returns `true` traverses without changing payloads.
The typed grid owns its nodes. Non-template grid configuration, lifecycle and
ID utilities remain in `w_OctreeGridBase.cpp`.

Cells average point RGB, initializing cell alpha to 1, then publish their retained
RGBA color clamped and rounded to RGBA8.
An explicitly configured `vColCellOcc` keeps the previous uniform color override.
It accepts `[r,g,b,a]`; a three-component override defaults to alpha 1.
The sample omits this setting so cell colors follow the point cloud. Remove it
from existing configurations to enable per-cell colors. For grid cells, `matCol`
scales the per-cell alpha; its RGB does not tint cells. The box shader uses the same
output color conversion as the point-cloud material.
`dTexpireCell` still removes old occupancy; viewer expiry uses the shared snapshot
publication time. An empty snapshot replaces previous boxes.

Both viewers retain the full ID and box geometry. Browser `GridBoxes.getCell(i)`
returns the ID bytes, RGBA, and a `THREE.Box3` for an instance; ImGui keeps an
`IMGUI_VIEWER_BOX` with UUID, center, size, and color. The browser picker uses
these records for selection and command sending. Rendering positions remain float32, so very deep cells can become
visually indistinguishable even though their 128-bit IDs remain exact.

## Verification

The grid and geometry tests use an existing `WITH_UNIVERSE=ON` build and Node.js.

```bash
python3 test/run_octree_grid_tests.py build
python3 test/run_web_geometry_tests.py build
node --test test/UI/octree_cells.test.mjs test/UI/web_geometry_protocol.test.mjs
```

These check cell IDs through depth 40, selection and remapping, and rejection
of older protocol versions. They also cover source caps, both backend viewers,
complete point frames above 64 MiB and rejection above the 256 MiB limit.

See the [C++ geometry regression runner](https://github.com/yankailab/OpenKAI/blob/master/test/run_web_geometry_tests.py),
[backend checks](https://github.com/yankailab/OpenKAI/blob/master/test/UI/WebGeometry.cpp), and
[browser protocol tests](https://github.com/yankailab/OpenKAI/blob/master/test/UI/web_geometry_protocol.test.mjs)
for the current suite.
