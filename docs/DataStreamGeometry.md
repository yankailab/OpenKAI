# DataObject ownership and interfaces

Images, depth, points, lines, maps, detections, tracked boxes, and IMU samples are owned by independent DataObjects. `*Frame` classes replace complete payloads with `set(...)` and copy them with `get(...)`. `*Stream` classes append timestamped elements with `add(...)` and copy retained histories with `get(...)`. Detection and tracking outputs use `d_BBoxStream`; IMU channels use `d_IMUStream`. Consumers resolve a DataObject name through `InstanceMgr::findDataObject` instead of calling a producer module. `OCTGRID_CELL` and selectable-grid cell interfaces remain grid-owned.

`d_BBoxStream`, `d_BytePacketStream`, `d_CANFrameStream`, `d_UGLIDCellStream`, and `d_PCLStream` inherit
`d_DataObjStream<T>` with `BBOX_OBJ`, `BYTE_PACKET`, `CAN_FRAME`, `UGLID_CELL_T`, and `GEOMETRY_POINT`
elements, respectively. Their shared `add(const vector<T>&, tStamp = 0)` copies
elements into a bounded ring without changing element timestamps. The optional
timestamp updates only the stream's `m_tStamp`; zero uses the current backend
time. `get(vector<T>&, tStampFrom = 0)` copies retained elements whose `m_tStamp`
is strictly greater than `tStampFrom`, in arrival order, and returns the stream's
update timestamp under the same lock. Reads are non-destructive.

Producers supply element timestamps, including byte packet timestamps:

```cpp
BYTE_PACKET packet;
packet.set(bytes, getTns());
packetStream.add({packet});
vector<BYTE_PACKET> packets;
uint64_t streamTimestamp = packetStream.get(packets, lastPacketTimestamp);
```

The returned stream timestamp is separate from the element cursor. Consumers
advance that cursor from the elements they process. Producers that require
incremental delivery must coordinate increasing, nonzero element timestamps;
the stream preserves duplicate, zero, and out-of-order timestamps as supplied.

`d_PCLStream` retains up to `nBuf` points (default 100000) in its ring. Its
`get(points, tStampFrom)` requires an explicit point-time cursor; zero selects
all retained points with nonzero timestamps. `d_PCLFrame` derives from `d_PCLStream`
and adds `get(points)` to copy the entire storage vector in physical buffer
order, including unused and zero-timestamp slots. It also provides
`set(points, tStamp)` to replace the whole vector, set `nBuf` to the input size,
and reset the ring write position to zero. Use each `d_PCLFrame` exclusively for
stream accumulation with `add` or whole-frame replacement with `set`.
Consumers needing arrival order use `get(points, tStampFrom)` instead.
An empty frame has `nBuf: 0`; a zero-capacity stream retains no points.
`clear(nBuf)` empties the ring and optionally changes capacity; `clear()` keeps
capacity. A stream producer can therefore target either storage class, while
frame consumers require a `d_PCLFrame` destination. Consumers decide temporal
validity and age; producers do not rewrite capture times or discard old points.

Declare each DataObject as a top-level launch object. DataObjects have no worker thread:

```json
{
  "image": { "type": "dataObject", "class": "d_RGBFrame" },
  "rgbd": { "type": "dataObject", "class": "d_RGBDFrame" },
  "points": { "type": "dataObject", "class": "d_PCLFrame" },
  "lines": { "type": "dataObject", "class": "d_LineFrame" },
  "imu": { "type": "dataObject", "class": "d_IMUStream" },
  "detections": { "type": "dataObject", "class": "d_BBoxStream" },
  "map": { "type": "dataObject", "class": "d_PCLMap" }
}
```

A DataObject can remain enabled when its producer is disabled. Its initial
payload contains no valid records; a `d_PCLFrame` whole-buffer read still returns
its configured `nBuf` zero-timestamp slots. DataObject names must be unique, and
configured readers require the matching type.

## Module configuration

DataObject link keys end in `In` for inputs and `Out` for outputs. The suffix describes the module's use of the object; DataObject class names stay unchanged. Corresponding C++ pointer names end in lowercase `in` or `out`, such as `m_pRGBin` and `m_pRGBout`.

| Module | Input | Output |
| --- | --- | --- |
| Camera/image producers | Device or file | `d_RGBFrameOut` |
| Image filters | `d_RGBFrameIn` (depth filter: `d_RGBFrameDepthIn`; mask: `d_RGBFrameMaskIn`) | `d_RGBFrameOut` |
| `w_OCVWindow`, `_GstOutput` | `d_RGBFrameIn` | Window or video output |
| `w_Contour`, `w_ArUco`, `w_YOLO26DetectONNX` | `d_RGBFrameIn` | `d_BBoxStreamOut` |
| `w_SingleTracker` | `d_RGBFrameIn`, target commands through `w_TrackerBase` | `d_BBoxStreamOut` |
| `w_APMavFollow`, `w_APMavLand` | `d_BBoxStreamIn`; optional `w_TrackerBase` and `d_BBoxStreamTrackIn` | Existing autopilot controls |
| `w_PCLFile`, `w_PCRecv` | File or transport as configured | `d_PCLFrameOut` |
| `_PCtransform` | `d_PCLFrameIn` | `d_PCLFrameOut` |
| `w_PCMerge` | `d_PCLFrameVectorIn` array | `d_PCLFrameOut` |
| `w_PCSend` | `d_PCLFrameIn` | Existing transport module |
| `w_PCRegistCol` | `d_PCLFrameIn` | `d_PCLFrameOut` |
| `w_LCAlign` | `d_PCLFrameIn`, `d_RGBFrameIn` | `d_PCLFrameOut` |
| `w_PCRegistICP`, `w_PCRegistGlobal` | `d_PCLFrameSourceIn`, `d_PCLFrameTargetIn` | Existing registration result |
| `w_OctreeGridPCL` | `d_PCLFrameVectorIn` array | Cell counts and persistent selection |
| `w_SelectableOctGridPCL` | `w_OctreeGridPCL` module link | Optional viewer cell snapshots and editing |
| `w_BenewakeTF`, `w_TOFSense` | `d_BytePacketStreamIn` | `d_PCLFrameOut` |
| `w_LeddarVu` | Modbus device | `d_PCLFrameOut` |
| `w_Livox1`, `w_Livox2` | Owned UDP sockets; `lvxIP` and host ports | `d_PCLStreamOut`; optional `d_IMUStreamOut` |
| `w_Airy`, `w_E1R` | Owned MSOP/DIFOP UDP sockets | `d_PCLStreamOut`; Airy also supports `d_IMUStreamOut` |
| `w_SLAMBase`, `w_GLIM` | `d_PCLFrameIn`; optional `d_IMUStreamIn` | `w_GLIM`: optional `d_PCLFrameOut` and `d_PCLMapOut` |
| RGBD camera modules | Device | `d_RGBFrameOut`, `d_RGBFrameDepthOut`, `d_RGBFrameIROut`, `d_RGBDFrameOut`, `d_RGBDFrameAlignedToRGBOut`, `d_RGBDFrameAlignedToDepthOut`, `d_PCLFrameOut`, `d_IMUStreamOut` |
| `w_WebGLIM` | `d_PCLMapIn` | Browser map stream |

Point pipeline inputs and outputs must use different streams. Replace old `_PointCloud`, `_GeometryBase`, `globalMapPCL`, and `vGeometryBase` data references with the applicable keys above. A former `_PointCloud` object used only for storage becomes a `d_PCLFrame` DataObject declaration; remove its `thread` and `nP` settings.

The `_PointCloud`, `_GeometryBase`, and `_Line` module classes have been removed.
Remaining former geometry subclasses inherit directly from `w_ModuleBase` and retain an optional
`w_TransformRigid *m_pTf` link. Point-cloud transforms use the linked module's combined pose,
including its parent chain. Without a link, the transform is identity. Point-cloud producers
declare a `d_PCLFrame *m_pPCLout` for whole-frame replacement, or a
`d_PCLStream *m_pPCLout` for incremental LiDAR packets, resolved from `d_PCLFrameOut`
or `d_PCLStreamOut` respectively. The referenced DataObject owns
the point data and remains managed by `InstanceMgr`. Use a `d_LineFrame` DataObject
declaration for line storage. Geometry viewers retain their existing typed input
streams and camera settings.

For example, a file, grid, and viewer can share one cloud without referring to the file module:

```json
{
  "filePoints": { "type": "dataObject", "class": "d_PCLFrame" },
  "pcFile": {
    "class": "w_PCLFile",
    "d_PCLFrameOut": "filePoints",
    "vfName": ["data/PointCloud/StanfordBunny/bun000.ply"]
  },
  "octGridPCL": {
    "class": "w_OctreeGridPCL",
    "bON": true,
    "d_PCLFrameVectorIn": ["filePoints"],
    "vSelectedCells": [],
    "nWfilMed": 1,
    "nWfilAvr": 1,
    "dTexpireCell": 0
  },
  "octGrid": {
    "class": "w_SelectableOctGridPCL",
    "bON": true,
    "w_OctreeGridPCL": "octGridPCL"
  },
  "viewer": {
    "class": "w_WebSelectableOctGrid",
    "port": 8080,
    "vGeometry": [{ "d_PCLFrameIn": "filePoints", "nP": 400000 }],
    "vSelectableOctGrid": [{ "w_SelectableOctGridPCL": "octGrid" }]
  }
}
```

`w_OctreeGridPCL` smooths each retained cell's cumulative point count through a
median filter followed by an average filter. Configure `nWfilMed` and `nWfilAvr`
in the backend's launch JSON; both default to 1 and values below 1 are clamped to
1. A window of 1 passes the input through, so smoothing is disabled by default.
Larger windows enable smoothing for each stage. The web viewer's **Occupancy
smoothing** controls load and apply both windows through `w_SelectableOctGridPCL`;
Save persists the applied values in the linked backend's configuration. Applying
changed windows restarts both histories from each retained cell's current count.
Windows count backend grid updates, including updates with
no new input, rather than elapsed milliseconds or point frames. The median
passes through its input until its window is full and uses the upper middle
sample for even windows; the average uses the samples
available so far and truncates to an integer count. Selection occupancy and
`nPminBuild` use this filtered count. Raw counts still accumulate for point/color
bookkeeping, and cell expiration immediately discards the cell and its filter
history. Clearing a payload or rebuilding the grid also resets filter history.

Both web and ImGUI geometry viewers retain `vGeometry`. Each entry names `d_PCLFrameIn`, `d_LineFrameIn`, or both, with an optional display `name`. Existing `nP`, `nL`, visibility, and material settings remain viewer limits and styling. The old `_GeometryBase` entry and `bFrame` setting are removed. `vSelectableOctGrid` remains unchanged. `w_WebGLIM` reads the stream named by `d_PCLMapIn`; its source `w_GLIM` writes that same stream through `d_PCLMapOut`.

## Bounding box and target streams

Replace detection canvas storage with a `d_BBoxStream` DataObject and remove its
worker-thread and drawing settings. Detectors and trackers resolve the stream
named by `d_BBoxStreamOut`; `w_APMavFollow` and `w_APMavLand` resolve detections
through `d_BBoxStreamIn`. DataObjects do not belong in a console's `vBASE` module
list. Each detector or tracker appends timestamped elements; existing history is
retained until the configured `nBuf` capacity evicts older elements.

`d_BBoxStream` owns copied `BBOX_OBJ` records. A record's `m_type` determines the
meaning of its position and dimensions:

| Type | `m_vPos` | `m_vDim` |
| --- | --- | --- |
| `obj_bbox` | Pixel coordinates `(left, top, 0)` | Pixel dimensions `(width, height, 0)` |
| `obj_tag` | Pixel center `(x, y)` and tag angle in degrees in `z` | Pixel radius in `x`; `y` and `z` are zero |

`m_vClass` stores class IDs (tag IDs for ArUco) and integer confidence percentages
from 0 to 100. `m_tStamp` records the element's capture or append time in
nanoseconds. Do not normalize detector output before appending it.

Producers use `add(objects, timestamp)` to append copies of detected or tracked
objects. The timestamp is assigned to the new elements; a zero/default timestamp
uses the current host clock. The stream keeps at most `nBuf` elements (default
1000), retaining the newest appended entries. Append order is preserved; element
timestamps may repeat or arrive out of order. An empty `add` does nothing and
preserves prior history and its timestamp. Missing detections, inference failure,
and stopped tracking therefore do not erase earlier records.

`get(objects)` copies the retained history and returns the timestamp from the
last nonempty append. Consumers determine validity, expiry, and selection from
each record's `m_tStamp`; the stream's update timestamp does not make older
elements fresh. Multiple appends can share one timestamp, and the last appended
element need not have the newest capture time. Consumers also own deduplication
or timestamp cursors when processing history and must not assume timestamp order.

Container dimensions are separate metadata:
`setContainerDim(Vector3f(width, height, 0))` sets them and
`getContainerDim()` returns them. Changing dimensions neither clears history nor
updates element timestamps. Target controllers use these image dimensions to
normalize pixel coordinates. The dimensions apply to all retained records;
keep a consistent image source and coordinate system for a stream's history.
Use separate streams for producers with different image dimensions or coordinate
systems. Reading dimensions and history is separate; they do not form an atomic
combined result.

Target control timestamps must use the host monotonic nanosecond clock returned
by `getTns()`. Detectors and trackers preserve image capture timestamps;
re-reading history cannot refresh an element's age. `w_APMavFollow` and
`w_APMavLand` reject records with future timestamps and records older than
`tOutTargetNotFound` (100 ms by default). A zero timeout disables the follower's
target-loss hold while retaining a 100 ms element freshness limit. Set this limit
with the expected camera and inference latency in mind.

Optional tracking uses a separate output stream. Configure a `w_SingleTracker`
with `d_RGBFrameIn` and `d_BBoxStreamOut`, then configure the follower's
`w_TrackerBase` with that tracker module and `d_BBoxStreamTrackIn` with the same
output stream. The tracker stream must differ from `d_BBoxStreamIn`. Starting
and stopping a track remain tracker commands; target geometry is read from the
DataObject. Tracking boxes use the same pixel
convention as detection boxes.

For landing tags, normalized area is the radius bounding square's area,
`4 * radius * radius / (image width * image height)`. Review existing `vSize`
and `vKdist` tag calibration when migrating: the former generic dimension-area
calculation returned zero for radius-only tag dimensions.

Run typed stream storage checks, including bounding boxes, against a rebuilt
OpenKAI executable with `WITH_IO=ON`, `WITH_PROTOCOL=ON`, and a compilation database:

```sh
python3 test/run_byte_packet_tests.py build --streams-only
```

See [Testing and debugging](6-test.md) for build requirements and other suites.

## Frame ownership and timing

d_RGBFrame, d_RGBDFrame, d_PCLFrame, d_LineFrame, and d_PCLMap use copying `set(...)` and
`get(...)` interfaces. `set` replaces the complete stored payload with a copy of
caller-owned data; `get` copies that payload into caller-owned output buffers.
Later writes to either copy do not change the other. d_BBoxStream and d_IMUStream
use append/get history interfaces instead. DataObjects have no shared snapshot
objects or revision counters.

For whole-frame DataObjects, `getTstamp()` cheaply reads the current timestamp.
Consumers can skip `get` when it matches their last timestamp. Because a writer can run between
these calls, record the timestamp returned by `get`: it is read under the same
lock as the copied payload. Timestamp zero denotes the initial empty stream.
A zero/default timestamp passed to image or geometry `set` uses the current
backend time.

```cpp
Mat image;
uint64_t lastTimestamp = 0;
if (imageStream->getTstamp() != lastTimestamp)
{
    lastTimestamp = imageStream->get(image);
    // image owns a copy; drawing on it does not change the stream.
}
```

`d_RGBFrame::get(Mat &image)` copies pixels. `d_RGBDFrame::get(Mat &rgb, Mat &depth)`
copies both images from the same update. Image dimensions come from the copied
matrices. `d_PCLFrame::get(vector<GEOMETRY_POINT> &points)` and
`d_LineFrame::get(vector<GEOMETRY_LINE> &lines)` copy the record vectors.
An empty `set` clears the stored payload; give it a changed timestamp so
polling consumers observe the clear.

`d_IMUStream::addGyro(value, stamp)` and
`addAcc(value, stamp)` append samples in constant time.
`get(deque<IMU_DATA> &gyro, deque<IMU_DATA> &acc)` copies both bounded histories,
each capped by `nBuf` (default 1000), and returns their common update timestamp.
Sample pairing, validity checks, and timestamp cursors belong to consumers such
as SLAM. A repeated or older timestamp appends without resetting the channel's
history; each consumer decides whether it can use the sample. Gyro and
accelerometer samples can arrive separately with the same timestamp, so an IMU
reader must inspect both copied histories and track each channel's sample
timestamps. Do not skip an entire IMU read merely because `getTstamp()` matches
the previous value.

Whole-frame DataObjects retain one complete payload, so a slow consumer can skip
updates. Their change detection uses timestamps only. Repeated timestamps are
indistinguishable even when the payload changed. Frame producers must supply
changed timestamps for updates that readers should observe. SLAM additionally
requires increasing capture times. `_PCtransform` preserves the input capture timestamp and
`w_PCMerge` uses the largest input timestamp. Transform configuration or expiry
changes with the same timestamp therefore remain invisible to timestamp-gated
consumers until a new capture timestamp arrives. These modules do not substitute
a host clock or synthetic update counter. Point records retain their individual
timestamps; zero is invalid. Expiration settings use nanoseconds in the
consumer's clock domain.

Grids ingest each changed stream timestamp once. Re-reading an unchanged frame
does not increase occupancy counts or refresh cell lifetime. Set `dTexpireCell`
to zero for persistent occupancy from a static file. Changing the grid root
clears occupancy and allows the current frame to be consumed once under the
new root.

Distance drivers (`w_BenewakeTF`, `w_TOFSense`, `w_LeddarVu`) publish raw readings
through a required `d_PCLFrameOut` DataObject. Each division occupies one
`GEOMETRY_POINT` slot; TOFsense indexes slots by sensor ID and retains the latest
reading of each ID. Positions are in meters in the horizontal XY plane, with +X
forward and Z zero. For division `i`, the angle is
`((i + 0.5) / nDiv - 0.5) * fovH` degrees. A single beam points along +X.
`m_vC.x()` contains amplitude (Benewake/TOFsense signal strength, or Leddar
amplitude divided by 64); the other color components are zero.

Frame updates and valid points use host reception timestamps in nanoseconds.
Unseen, out-of-range (`vRange` is lower-inclusive, upper-exclusive), and invalid
TOFsense status readings have zero position and zero point timestamp, retaining
their division slot. Consumers must check the point timestamp before reading
the position. A scalar consumer reads `points.front().m_vP.norm()` after checking
that the frame is nonempty and the first point is valid. `w_APMavLand` now links
its distance input using `d_PCLFrameIn` instead of a sensor module reference.

Distance drivers no longer expose source type or scalar aggregation APIs. The
old `nMed`/`nAvr` filtering settings are removed because output uses raw distances;
`fovV`, `calibScale`, and `calibOffset` previously did not affect these readings
and are no longer loaded. `nDiv` and `fovH` apply to TOFsense and LeddarVu;
Benewake always publishes one beam. Leddar's register and `0x41` read modes both
publish complete frames; `0x41` keeps the nearest valid return per division and
invalidates divisions without detections.

Livox1, Livox2, Airy, and E1R append each decoded packet directly to
`d_PCLStreamOut`. They retain no private cloud history or host frame assembly.
Buffer capacity belongs to the destination's `nBuf`. The drivers preserve point
capture timestamps; the stream update timestamp records host publication time.
Clearing a driver clears its destination. IMU publication remains independent.
The supplied viewer/SLAM profiles use `d_PCLFrame` destinations so readers can
snapshot the retained ring. LiDAR SLAM profiles set `scanDurationMs: 100` on
`w_GLIM`, which selects fresh points from the latest capture-time window and
tracks its own cursor rather than replaying the entire retained history.

`d_PCLMap::get(vector<Submap> &submaps, uint64_t &session)` copies each submap's
local point vector and pose, copies the SLAM session ID, and returns the map
timestamp. Session identifies an estimator lifecycle; it is not an update
counter. Viewers retain their own copied map and send only changed poses or new
geometry over the network. Replacing geometry under an existing submap ID
requires a changed submap timestamp. Geometry viewers use W3D8. The GLIM viewer
uses GLM3 with map timestamps. Legacy wire decoders are not supported.

## Examples and scope

Updated launches include `Detectors.json`, `WebViewer3D.json`, `ImGUI.json`, `APmav_drive.json`, `Orbbec.json`, `Scepter.json`, `GLIM_orbbec.json`, `GLIM_scepter.json`, and `w_GLIM.json`. `Livox1.json` is the standalone Avia-generation LiDAR example; `Livox2.json` is the Mid-360 example. Set `Lvx1.lvxIP` to the sensor address. Both Livox drivers own their UDP sockets, select the host address from the route, and accept host ports directly on the instance. They decode their respective Ethernet protocols without an external Livox SDK and append to `d_PCLStream` (or derived `d_PCLFrame`) and optional `d_IMUStream` objects. Their web viewers use the existing geometry streaming protocol. See the [Livox1 setup and controls](https://github.com/yankailab/OpenKAI/blob/master/html/viewer/w_Livox1/README.md) for model support and legacy protocol settings. Build LiDAR with `WITH_SENSOR` and `WITH_UNIVERSE`; the examples' WebSocket command service also needs `WITH_IO`. Open3D is not required. `w_GLIM.json` declares input streams but needs a producer to populate them.

The old `_IMUbase` preview modules are absent from the migrated examples; camera and LiDAR IMU data go to `d_IMUStream`. The `w_LCAlign.json` launch now uses point and image DataObjects but retains legacy viewer and IMU settings. Legacy `.kiss` launches still reference older Tools/Open3D interfaces and are not migrated examples. Open3D point registration now uses the point stream keys above, while its registration and visualization algorithms still require `USE_OPEN3D`. Other `USE_OPEN3D` interfaces remain outside this migration.

## Point transport and validation

`w_PCSend` and `w_PCRecv` use only PCL2. Every packet is little-endian and has a 24-byte header: four-byte `PCL2` magic, packet byte count (`u32`), frame timestamp (`u64`), total point count (`u32`), and first point index (`u32`). Each 32-byte record contains XYZRGB (`6 × float32`) and its timestamp (`u64`). There is no native-struct padding. The receiver publishes only a complete frame; an empty frame is represented by its header. Older point transport layouts are unsupported.

Run the stream, viewer, geometry, grid, LiDAR, and SLAM-input checks against a
rebuilt OpenKAI executable with the relevant modules enabled:

```sh
python3 test/run_byte_packet_tests.py build --streams-only
python3 test/run_transform_rigid_tests.py build
python3 test/run_octree_grid_tests.py build
python3 test/run_web_geometry_tests.py build
python3 test/run_livox1_tests.py build
python3 test/run_livox2_tests.py build
python3 test/run_glim_timing_tests.py build
node --test test/UI/*.test.mjs
```

These checks use synthetic data and do not start hardware devices. See
[Testing and debugging](6-test.md) for dependencies and build options.

### Rigid transform modules

Pose configuration belongs to a `w_TransformRigid` instance. Set `vT` to XYZ translation
and `vR` to an XYZW quaternion; rotations are normalized, and angles use radians in
roll, pitch, yaw order (Rz * Ry * Rx). Modules reference their pose by name:

```json
{
  "robotPose": {"class": "w_TransformRigid", "vT": [1, 0, 0]},
  "lidarMount": {
    "class": "w_TransformRigid",
    "w_TransformRigidParent": "robotPose",
    "vT": [0, 0, 0.5],
    "vR": [0, 0, 0, 1]
  },
  "lidar": {"class": "w_Livox2", "w_TransformRigid": "lidarMount"}
}
```

This illustrates pose links only; keep the driver's required network and output settings.
Alternatively, a parent can list `w_TransformRigidChildren` by instance name. Either end
establishes the same edge; duplicate edges are coalesced, and cycles or conflicting parents
fail linking. Link the tree before starting workers. The combined pose is `parentCombined * local`.
Setters and getters update the combined pose immediately, and the worker wakes child modules
with `catchUp()` when it changes. Pose getters return synchronized value snapshots.

Configure pose only through the linked `w_TransformRigid` instance's `vT` and `vR`.
Sensor configuration and web controls do not expose pose aliases. Navigation, SLAM,
and autopilot modules publish their pose through the same link. A consumer's
`loadConfig` and `saveConfig` handle its own parameters and owned embedded objects.
Saving a publisher from its web viewer preserves linked instances' configuration,
including the transform's existing JSON. Save pose configuration explicitly through
the `w_TransformRigid` instance during integration.
`w_TransformRigidParent` and `w_TransformRigidChildren` replace the old transform
base's tree keys.
