# OpenKAI w_GeometryBase viewer

Open `index.html`, enter the backend host and port, and click **Start**, or open
`http://localhost:8080/` while the backend is running. Drag to orbit, right drag to
pan, and scroll to zoom. The viewer shows point clouds and lines with a connection
bar and statistics. Camera pose, automatic fitting, and the reference grid come
from the backend configuration.

The backend serves this directory, including the vendored three.js assets, and
mounts `../../common/` at `/common/` for shared styles, scripts and the logo. Keep
that relative layout when copying the viewer. No npm, CDN, or separate web server
is required. Enable `WITH_UNIVERSE` when building OpenKAI. CMake copies and
installs the web viewers and their shared assets.

```json
"viewer": {
  "class": "w_WebGeometry",
  "bON": true,
  "thread": { "fps": 30 },
  "host": "0.0.0.0",
  "port": 8080,
  "nPbuf": 400000,
  "nLbuf": 10000,
  "dTexpire": 0,
  "bAutoBound": true,
  "bShowGrid": true,
  "vGeometry": [
    { "d_PCLFrameIn": "points", "nP": 400000, "nL": 0, "matPointSize": 2 },
    { "d_LineFrameIn": "lines", "nP": 0, "nL": 10000 }
  ]
}
```

`vGeometry` resolves independent `d_PCLFrame` and `d_LineFrame` DataObjects through
`d_PCLFrameIn` and `d_LineFrameIn`. Declare
those streams in the launch configuration and connect producers to the same
names. A source entry may contain either or both stream types; `name` optionally
sets its display label. Per-source `nP` and `nL` are capped by `nPbuf` and
`nLbuf`; zero disables that type for the source. `bVisible` and the fallback
color `matCol` control rendering.

Each changed stream timestamp replaces the complete point or line frame,
including empty publications that clear the display. `dTexpire` filters individual
record timestamps in nanoseconds; zero disables expiry. The backend copies
source records with `get` and reuses those copies and encoded data until the
stream timestamp changes or records expire. LiDAR snapshots include the ring's
physical slots; the viewer omits zero timestamps and nonfinite positions before
applying its rendering cap in storage order. `nBuf` controls point retention.
Expiry compares capture times with backend monotonic time, so keep `dTexpire`
zero when a sensor uses a different clock. Equal timestamps cannot signal a
changed payload. `bFrame` and module-based geometry sources are no longer used.

The viewer uses the same [version-8 protocol](../../../docs/3D/WebViewer3D.md#binary-protocol-version-8)
as `w_WebSelectableOctGrid`: `/stream/points` and `/stream/lines`, JSON `hello`, binary
RGB snapshots, and `start`/`next` flow control. Each connection reconnects and
clears independently. The backend reuses the existing protocol serialization.
Cell streams and `w_JSONCmd` commands are not part of this viewer.

Regression checks for both geometry viewers are documented in
[the OpenKAI test guide](https://github.com/yankailab/OpenKAI/blob/master/docs/6-test.md#tests-without-an-openkai-build).
