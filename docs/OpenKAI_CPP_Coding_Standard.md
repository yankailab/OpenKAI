# OpenKAI C++ Coding Standard ver.2

[Classes](#class-names) · [Identifiers](#identifiers) · [Layout](#files-and-layout) · [Functions](#functions-and-ownership) · [Exceptions and callbacks](#exceptions-macros-and-callbacks) · [Lifecycle](#module-lifecycle) · [Configuration](#configuration-and-commands) · [Data](#data-and-time) · [Review](#review-checklist) · [Tools](#tooling)

Developers and coding agents apply these rules to OpenKAI C++ sources, headers, tests and samples. Exclude third-party dependencies, generated code and firmware. Follow the standard when adding or changing code, even where neighboring code differs.

## Class names

**Choose one form by role for every new and existing class.** Never stack prefixes.

| Class role | Required form | Examples |
| --- | --- | --- |
| Worker | `w_PascalCase` | `w_Camera`, `w_Thread` |
| DataObject | `d_PascalCase` | `d_RGBFrame`, `d_PCLStream` |
| Ordinary class | `PascalCase` | `FrameDecoder`, `InstanceMgr` |

### How to classify a type

| Case | Deciding rule |
| --- | --- |
| Worker hierarchy | Use `w_` for `w_Thread`, `w_ModuleBase` and all direct and indirect subclasses, including abstract and intermediate bases. |
| DataObject hierarchy | Use `d_` for `d_DataObjBase` and all descendants, including templates, intermediate bases, frames and streams. |
| Payload or helper | Use PascalCase for ordinary records, containers, algorithms and services. `d_FrameStatsStream` carries `FrameStats`. A consumer keeps its own role. |
| Manager or service | `InstanceMgr` and `JsonCfg` are ordinary classes. Factory registration alone cannot determine a role. |
| Caller-driven method | `PID::update(v, sp, dT)` runs on the caller’s thread. `PID` stays unprefixed. |
| Internal thread | `HttpServer` can own an I/O thread. `w_HttpServer` implements the OpenKAI worker lifecycle. |

### Worker loops

| Loop | Implementation |
| --- | --- |
| Own loop | Match the family with `void update() override` or `void update(void) override`. |
| Inherited loop | Keep `w_` and override the intended hook. `w_GLIM` supplies `updateSLAM()` inside `w_SLAMBase::update()`. |
| Split loops | `w_SerialPort` supplies hooks for `w_IOBase::updateR()` and `updateW()`. |

Never add a dummy `update()` or start a second worker to satisfy a naming check.

### Files, registration and configuration

Factories stringify the class token. Match its exact spelling in file stems and launch `"class"` fields. Instance names such as `cam` are independent.

| Item | Exact spelling |
| --- | --- |
| `w_` files | `w_FrameReader.h` and `w_FrameReader.cpp` |
| `w_` factory | `ADD_MODULE(w_FrameReader)` |
| `w_` launch | `"class": "w_FrameReader"` |
| `d_` files | `d_FrameStatsStream.h` and `d_FrameStatsStream.cpp` |
| `d_` factory | `ADD_DATA_STREAM(d_FrameStatsStream)` |
| `d_` launch | `"type": "dataObject"` and `"class": "d_FrameStatsStream"` |
| Private helper | `FrameDecoder.h` and `FrameDecoder.cpp`. No factory or launch entry. |

## Identifiers

| Element | Naming rule |
| --- | --- |
| Namespaces | Place modules in `kai`. Extend helpers in their established namespace, such as `kai::airy`. |
| Functions and methods | Use lowerCamelCase. Prefer verbs or queries such as `readFrame`, `setTargetFPS` and `getPose`. |
| Locals and parameters | Use lowerCamelCase without `m_`, as in `frameRate` or `pManager`. |
| Class and struct fields | Use `m_` plus lowerCamelCase, as in `m_frameRate` and `m_bRunning`. |
| New value types and aliases | Use PascalCase, as in `FrameTiming` and `FrameIndex`. |
| New enums | Prefer `enum class` with PascalCase values such as `CameraState::Running`. Fix numeric values and width for serialization. |
| Established families | Keep related struct, enum, enumerator and protocol spellings such as `BYTE_PACKET`. Apply lowerCamelCase to variables and functions. |
| Constants | Use typed `constexpr` with `kPascalCase`, as in `kMaxPacketBytes`. Runtime `const` locals follow local naming. |
| Macros and guards | Use project or feature prefixes such as `WITH_SENSOR` and `USE_OPENCV`. Separate guard path components with single underscores, as in `OPENKAI_VISION_W_FRAME_READER_H`. |
| Reserved names | Never use double underscores or begin with an underscore followed by an uppercase letter. Avoid all leading underscores in the global namespace. |

### Short names and hints

Use a short hint only when it clarifies the name. Keep prefixes simple. A pointer hint conveys no ownership.

| Hint | Common meaning | Member example | Local example |
| --- | --- | --- | --- |
| `p` | Pointer or buffer | `m_pFrame` | `pFrame` |
| `v` | Container or vector | `m_vInputs` | `vInputs` |
| `b` | Flag or option | `m_bReady` | `bReady` |
| `n` | Count or size | `m_nFrames` | `nFrames` |
| `i` | Index | `m_iFrame` | `iFrame` |
| `t` | Time or timestamp | `m_tCaptureNs` | `tNowNs` |

- Retain SDK spelling and domain acronyms such as `IMU`, `RGB` and `PCL`. Include units where ambiguous.
- Use familiar abbreviations like `cfg`, `ctrl`, `msg`, `buf`, `pos`, `dim`, `src`, `dst` and `idx` when nearby names remain distinct.
- Reserve single letters such as `i`, `j` and `x` for short loops and mathematical expressions. Give longer-lived state descriptive names.

### DataObject links

Direction is relative to the module. The link value identifies the shared instance.

| Element | Convention |
| --- | --- |
| Pointer | End member and local names with `in` or `out`, as in `m_pRGBin`, `m_pPCLout` and `pFramein`. |
| New link key | Append `In` or `Out` to the full class name, as in `d_RGBFrameIn` and `d_PCLStreamOut`. Preserve published keys. |
| Producer | `d_FrameStatsStream *m_pStatsout` → `"d_FrameStatsStreamOut": "stats"` |
| Consumer | `d_FrameStatsStream *m_pStatsin` → `"d_FrameStatsStreamIn": "stats"` |

## Files and layout

### Headers and implementation files

| Topic | Rule |
| --- | --- |
| Language | Publish C++17 as a public requirement. Disable extensions. Keep standalone Airy and E1R parsers C++11-compatible. |
| File pairs | Match `.h` and `.cpp` stems to the class name. Export public `*.h` headers. Small utilities may be header-only. |
| Definitions | Keep templates in headers unless explicitly instantiated. Small accessors may stay inline. Put substantial processing in `.cpp` files and keep private implementation helpers file-local. |
| Header hygiene | Use unique path-based guards consistent with the subsystem. Include direct dependencies, qualify names and avoid global `using namespace`. Each header must stand alone. |
| Include order | Include the matching header first in a `.cpp` unless SDK ordering requires an exception. Group quoted local headers separately from system and SDK angle-bracket headers. |
| Features | Align `WITH_*` subsystem and `USE_*` dependency guards across includes, declarations, definitions, CMake and registration. Guard optional SDK types and test both feature states. |
| Encoding | Preserve existing line endings. Use UTF-8 and LF for new files. |

### Braces, indentation and spacing

**Brace every branch and loop**, including single-statement guards and early returns.

| Element | Convention |
| --- | --- |
| Braces | Use Allman style for namespaces, types, functions and control blocks. Put opening braces and `else` on their own lines. |
| Control flow | Brace each `if`, `else if`, `else`, `for`, `while` and `do` body. Keep an `else if` chain together. |
| Indentation | Use one tab per level with four-column tab stops. Keep consistent four-space indentation in existing files. Never mix styles within a block. |
| Scope | Indent namespace, class, function and control-block contents. Align access labels with the class opening brace. Indent members one level further. |
| Parentheses | Use a space after control keywords, as in `if (ready)`. Omit spaces inside parentheses and between a function name and `(`, as in `readFrame()`. |
| Operators | Space binary and assignment operators. Follow commas with a space. |
| Pointers and references | Prefer `d_RGBFrame *pFrame` and `const json &request`. Retain consistent local spacing in existing declarations. |
| Wrapping | Target 100 columns. Break signatures, calls and conditions at logical boundaries. Align continuations consistently. Avoid whole-file reflow. |

### Logical groups

Use **one blank line** between meaningful groups. Keep related work together by purpose, even when types differ.

| Location | Grouping rule |
| --- | --- |
| Class | Order construction and destruction, lifecycle, public operations, helpers and callbacks, then state. Mirror this order in `.cpp` definitions. Preserve base interfaces and access boundaries. |
| Definitions | Separate adjacent functions, classes, structs and enums. Separate struct fields from methods. |
| Function body | Separate validation, setup, processing and result handling when distinct. Keep related settings, calculations and complete control blocks together. |
| Continuity | Avoid blank lines between every statement or between `if` and `else`. Add a short section comment only when the purpose is unclear. |

## Functions and ownership

### Declarations and statements

**One variable per declaration. One standalone statement per line.** Apply both rules to locals, pointers, members and struct fields. Keep assignments, calls, returns and branch bodies on separate lines.

| Situation | Rule |
| --- | --- |
| Compound syntax | The clauses of a `for` header, parameter lists and aggregate initializers may share a line. Declare only one variable per loop declaration. |
| Placement | Declare variables near use and group related declarations. Initialize values deliberately. |
| Defaults | Place simple member defaults beside header declarations. Handle resources and runtime values in constructors. Prefer `explicit` constructors. |
| Types | Use `struct` for independent values and `class` for invariants. Use `const` for unchanged values and `nullptr` for null pointers. Use named casts. Check ranges before narrowing. |
| Deduction | Use `auto` for obvious types or cumbersome iterators. Spell out types when units, width or an API contract matters. |

### Flat control flow

- Validate preconditions first. Return early on failure and use `continue` to skip invalid items. Omit `else` after a branch that exits.
- Keep each function focused on one operation or lifecycle stage. Extract named helpers to reduce deep nesting or isolate reusable work.
- Keep the normal path flat without obscuring necessary branches or loops. Avoid nested ternaries and expressions with multiple side effects. Ensure every exit releases locks and resources.

### Interfaces and lifetime

| Interface | Rule |
| --- | --- |
| Inputs | Pass small inputs by value. Use `const T &` for larger borrowed inputs to avoid copies. |
| Outputs | Prefer return values or named results. Use `T &` for required mutable outputs and `T *` for nullable borrowers. |
| Absence | Use `std::optional` when zero is valid. Document nullability, buffer reuse and lifetimes. |
| Signatures | Match the surrounding `()` or `(void)` convention. Preserve base signatures and mark new overrides with `override`. |
| Guarantees | Use `[[nodiscard]]` for results callers must handle and `noexcept` only for genuine no-throw guarantees. |

| Resource | Ownership rule |
| --- | --- |
| Lifetime | Use RAII. Prefer values, containers and `std::unique_ptr`. Reserve `std::shared_ptr` for shared ownership. |
| Direct owner | Wrap SDK handles with the correct release operation. Define or delete copy and move operations deliberately. |
| Manager lookup | Treat results as borrowed. Recover the original base pointer and check `dynamic_cast` for concrete links. Never delete lookup results. |
| External registration | The manager takes cleanup responsibility on success. |

## Exceptions, macros and callbacks

### Error handling

| Situation | Required behavior |
| --- | --- |
| Routine failure | Use explicit status or return values for validation and recoverable errors. Avoid exceptions for ordinary branching. |
| Necessary catch | Use `try` and `catch` only when necessary or required by an API. Catch specific errors at the narrowest useful boundary and report the cause. Never silently report success. |
| Containment | Handle parser, SDK and worker failures at their boundaries. Never let exceptions escape worker entries, SDK callbacks, destructors or C interfaces. |

### Macros

Prefer named functions, templates and typed `const` or `constexpr` values. Introduce macros only when preprocessing is required or readability improves substantially. Keep guards, feature switches, logging and registration macros.

| Existing macro | Behavior |
| --- | --- |
| `IF_`, `IF_F`, `IF_N` | If true, return without a value, with `false` or with `nullptr`, respectively. |
| `NULL_`, `NULL_F`, `NULL_N` | If null, return without a value, with `false` or with `nullptr`, respectively. |
| `IF_CONT` | On a true condition, continue the enclosing loop. |
| `IF_Le_F` | On a true condition, log the error and return `false`. |
| `DEL`, `DEL_ARRAY` | Delete the object or array and set the pointer to `nullptr`. |

Reuse these macros only where their effect is clear. Prefer explicit braced guards when a macro would hide an exit or return value. Brace enclosing branches and loops. Avoid arguments with side effects. Never add a macro family solely for brevity.

### Callbacks

Prefer a member function, file-local helper, static adapter or named stateful callable. An SDK callback alone does not require a lambda. Use a lambda only when unavoidable. Keep it small, make captures and lifetimes explicit, and delegate substantive work to a named function.

## Module lifecycle

Reuse the established method names and relevant base implementations. `InstanceMgr` loads DataObjects before modules. At construction, set safe defaults and defer device I/O and thread startup. Bind the owning `JsonCfg` and instance node before loading configuration.

| Method | Typical responsibility |
| --- | --- |
| `loadConfig` | Load the parent first. Read local settings from the bound JSON. Retain optional defaults and validate required values. |
| `saveConfig(bool bExport)` | Update the bound JSON in place, parent first. Only the initiating call with `bExport == true` writes the launch file. |
| `link` | Resolve JSON references through the bound `InstanceMgr`. Fail on missing required links or wrong target types. Distinguish required inputs from optional outputs. |
| `check` | Verify the prerequisites for the requested operation. |
| `start` | Start each required worker once. Roll back started workers on partial failure. |
| `getUpdate` | Keep the static thread adapter short. `w_ModuleBase::start()` starts the thread and the adapter delegates to the instance’s private virtual `update()`. |
| `update` or hook | Run the loop and call named processing methods. Respect pause, resume, cancellation and pacing. |
| `stop`, `close`, destructor | Stop work, join workers and release owned resources. Support repeated shutdown after partial startup. |
| `console(void *)`, `draw` | Report terminal state or render diagnostics. |
| `jsonCmd(const json &, void *)` | Handle application commands routed by the JSON dispatcher. |

### Concurrency

| Situation | Rule |
| --- | --- |
| Reload | Before replacing a worker, stop and join it or use a documented live reload path. |
| Loop limits | Bound queues, retries and waits. Reuse storage in deadline-sensitive loops. Document overload behavior. |
| Locking | Use scoped locks in a consistent order. Never join while holding a lock the worker needs. |
| Dispatch | For new callbacks, snapshot state and unlock before invoking external code. Preserve guarantees such as MAVLink callback removal during dispatch. |
| Shutdown | Wake all dependent workers before joining. A stop request alone cannot confirm completion. Join before destroying derived state or releasing resources still in use. |

## Configuration and commands

| Boundary | Contract |
| --- | --- |
| Reads | Group `jKv` reads by device or concern to match the member declarations. Check which overload is used. Invalid optional values can throw. |
| Keys | A key may mirror a member without `m_`. Never rename a JSON key automatically. |
| Round-trip | Save every setting loaded through `jKv` using the same key, JSON shape and external units. Save current values and retain initialization-only settings in members where needed. |
| Conversions | Reverse load-time conversions on export. For `scanTimeoutMs`, `250` ms becomes `250000000` ns internally and exports as `250` ms. |
| Ownership | Load and save only local settings, inherited fields and owned embedded objects. Preserve unknown fields and links. |
| Linked instances | Never load, save or modify a linked instance through a borrowed pointer. Each instance manages its configuration. Coordinate changes in the integration layer. |
| Commands | Validate patches before publishing state. Preserve dispatch, request IDs, error fields, framing and wire formats. |
| Persistence | Saving launch configuration must never trigger a persistent sensor write. |

### `saveConfig(bool bExport)`

| Stage | Required behavior |
| --- | --- |
| Declaration | Omit default arguments on new declarations. Preserve published defaults until callers are explicitly updated. |
| Parent | Call the parent saver with `false` first. Return `false` if it fails. |
| Local state | Update known fields in `*m_pJ` in place. Pass `false` to owned embedded savers. |
| `saveConfig(false)` | On success, return `true` without writing a file. |
| `saveConfig(true)` | Only the initiating export writes. Call `m_pJcfg->saveToFile()` once and return its result. |

### Logging and comments

| Topic | Rule |
| --- | --- |
| Diagnostics | Use the class’s logging helpers. Identify the operation, device or instance, and cause. Avoid repeated hot-loop messages without a clear diagnostic purpose. |
| Comments | Use `//` followed by a space. Explain intent, units, coordinate systems, SDK restrictions, ownership, locking or non-obvious decisions. Skip obvious narration. |
| Attribution | Preserve upstream notices, licenses and credits. Never invent author names or creation dates for file banners. |

## Data and time

| Data access | Contract |
| --- | --- |
| Frames | Copy the payload. |
| Typed streams | Keep bounded history. Return independent snapshots in arrival order. Instantiate supported types alongside template definitions. |
| Zero-copy views | Document ownership, validity period, release and overrun behavior. |
| Point clouds | `d_PCLFrame::get(dest)` copies all slots, even unused ones. `get(dest, 0)` selects positive timestamps in arrival order. Use either `set` or `add` per frame. |
| Radar | `d_RadarObjStream::latest()` must show an empty current scan even when history contains earlier detections. |

### Stream cursors

| `get(dest, from)` | Rule | Example |
| --- | --- | --- |
| Input | Element timestamps | `[10, 10, 3, 0]` |
| Selection | Strictly later than `from` | `3` selects `[10, 10]` |
| Return value | Stream update time | `1000` |
| Next cursor | Advance by processed element times | Use `10` so a later `11` is visible |

Specify how producers handle equal or late arrivals.

### Clocks, geometry and packets

| Boundary | Required behavior |
| --- | --- |
| Clocks | `getTns()` uses host monotonic time. Preserve sensor clock origins. Compare aligned timestamps only. Check ordering before unsigned subtraction. |
| Units | Convert at boundaries. Send 64-bit nanoseconds to browsers as decimal strings. |
| Geometry | Document axes, frames, units, rotations and quaternion order. Store `vR` as `[x, y, z, w]`. Eigen’s quaternion constructor takes `(w, x, y, z)`. |
| Packets | Validate lengths, fixed widths, byte order and session boundaries before decoding. |

## Review checklist

| Check | Verify before acceptance |
| --- | --- |
| ☐ Roles | Check inheritance, worker hooks and ordinary helpers. Match prefixes, files, factory tokens and launch names. |
| ☐ Names | Verify `m_` on fields only, lowerCamelCase on variables and functions, clear abbreviations and correct DataObject directions. |
| ☐ Layout | Check indentation, logical groups, blank lines, braced bodies, single-variable declarations and one standalone statement per line. |
| ☐ Control flow | Check early exits, focused helpers and cleanup. Verify the need for exceptions, macros and lambdas. |
| ☐ Lifecycle | Test failed startup, repeated shutdown, lock order, callback removal and borrowed lifetimes. |
| ☐ Data | Test configuration round-trips, cursors, empty reads and units. Preserve public APIs, binary layouts and wire behavior. |
| ☐ Build | Test both feature states and installed headers. Run regressions with a matching build and compilation database. Record failures and coverage gaps. |
| ☐ Streams | For stream changes, run the stream-only suite with `WITH_IO` and `WITH_PROTOCOL` enabled. |
| ☐ Editor | Compare schema checks before and after edits. Distinguish digest or line shifts from semantic changes. Review catalog and browser mirror updates together. |
| ☐ Scope | Respect SDK contracts and feature guards. Keep unrelated formatting, renames and migrations out of functional changes. |

## Tooling

| Topic | Tooling rule |
| --- | --- |
| Profiles | Advisory. Use compatible versions. Check indentation first and apply suggestions to new files or edited ranges. |
| Filters | Cover owned C++. Exclude firmware, generated files and imported code, including individual vendor headers in project folders. |
| Naming | Review by role. Keep `bugprone-reserved-identifier` advisory. Neither role prefix needs an exception. |
| Auto-fixes | Disable automatic public renames, brace insertion and include sorting. |

### Suggested `.clang-format`

```yaml
BasedOnStyle: LLVM
Standard: c++17
ColumnLimit: 100
UseTab: ForIndentation
TabWidth: 4
IndentWidth: 4
ContinuationIndentWidth: 4
NamespaceIndentation: All
IndentAccessModifiers: false
AccessModifierOffset: -4
BreakBeforeBraces: Allman
DerivePointerAlignment: false
PointerAlignment: Right
ReferenceAlignment: Right
SortIncludes: Never
IncludeBlocks: Preserve
AllowShortBlocksOnASingleLine: Never
AllowShortEnumsOnASingleLine: false
AllowShortFunctionsOnASingleLine: None
AllowShortIfStatementsOnASingleLine: Never
AllowShortLambdasOnASingleLine: None
AllowShortLoopsOnASingleLine: false
InsertBraces: false
```

### Suggested `.clang-tidy`

```yaml
Checks: >-
  -*,
  bugprone-unused-raii,
  bugprone-use-after-move,
  cppcoreguidelines-narrowing-conversions,
  modernize-use-nullptr,
  modernize-use-override,
  performance-unnecessary-value-param,
  readability-braces-around-statements,
  readability-isolate-declaration
HeaderFilterRegex: '(^|.*/)(src|samples|test)/'
ExcludeHeaderFilterRegex: '(^|.*/)(Dependencies|3rdparty|third_party|generated|firmware)/'
WarningsAsErrors: ''
```
