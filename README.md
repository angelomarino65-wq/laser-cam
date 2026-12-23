# Laser CAM

Open-source desktop CAD/CAM for laser cutting and engraving with GRBL 1.1+.

This repository starts with a C++20/Qt 6 desktop MVP: raster/SVG import, bitmap
contouring, editable contour vertices, safe G-code generation and buffered GRBL
streaming. The core geometry and G-code compiler are independent of the UI.

## Build

Dependencies: CMake 3.21+, a C++20 compiler, Qt 6.4+ Concurrent, Widgets,
SerialPort, Svg and Qt Test.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
./build/laser-cam
```

## Current MVP

- Import PNG, JPG, BMP and SVG. SVG is rasterized for tracing; DXF import is not
  implemented yet.
- Trace dark bitmap regions with adjustable thresholding, small-component
  filtering, hole preservation and polyline simplification.
- Edit traced vertices by dragging; Shift-click adds a vertex to the nearest
  contour segment and Delete removes the selected vertex.
- Generate millimeter G-code with bounds checking, configurable power, feed,
  pass count and M3/M4 laser mode.
- Connect to a GRBL serial port and stream through a bounded acknowledgement
  byte window with a timeout watchdog; issue status, homing, bounded jog, hold,
  resume and reset commands.

## Safety

This software cannot make a laser machine intrinsically safe. Verify the
machine's travel limits, work coordinate system, homing and G-code with the
laser disabled before cutting. GRBL feed hold is not a safety-rated laser
interlock; use a hardware interlock that disables laser power on pause,
disconnect, controller reset or emergency stop. M4 (dynamic laser mode) is
preferred for motion-dependent output when supported and enabled by the
controller. Never rely on a host-side `M5` reaching a disconnected controller.

The configured work area is a software check, not a substitute for correctly
configured GRBL soft limits and physical limit switches.

## Architecture

- `src/core`: unit-aware geometry, bitmap tracing and deterministic G-code
  compilation; no UI or serial state.
- `src/app`: Qt canvas, document controls and GRBL serial transport.
- `tests`: focused geometry, tracing and G-code safety checks.

Planned follow-up milestones are direct SVG/DXF vector import, Bézier node
editing and undo/redo, kerf offsets, job simulation, project persistence and
expanded hardware-in-the-loop tests.

## License

MIT; see [LICENSE](LICENSE).
