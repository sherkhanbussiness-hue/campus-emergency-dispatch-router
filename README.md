# Campus Emergency Dispatch & Traffic Router

Copyright © 2026 [Sher Khan](https://github.com/sherkhanbussiness-hue). [MIT License](LICENSE) · [Live demo](https://campus-emergency-dispatch-router.vercel.app) · [Citation](CITATION.cff)

Explore a fictional campus with 18 locations, 31 two-way roads and two ambulances. The native C++17 simulator dispatches the fastest available unit, queues waiting incidents and replans routes when road conditions change. The interactive web demo focuses on route planning and the search trace.

## Building on Windows 11

Install Git, CMake 3.24 or newer, and Visual Studio 2022 with **Desktop development with C++**. In Developer PowerShell, open the directory containing `CMakeLists.txt`. The first configure needs internet access for GLFW 3.4, Dear ImGui v1.91.5-docking, nlohmann/json 3.11.3 and Catch2 v3.7.1.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
.\build\Release\dispatch_cli.exe --map build\Release\data\campus.json --from N16 --to N10 --compare
.\build\Release\dispatch_gui.exe
```

For a Debug build in the same Visual Studio build tree, run the following commands.

```powershell
cmake --build build --config Debug --parallel
ctest --test-dir build -C Debug --output-on-failure
```

Keep the `data` directory next to each executable. Building either app refreshes the two JSON files, including when only data has changed. The GUI needs an OpenGL 3.0 driver. The CLI and tests run without opening a window.

### Windows verification

The tested toolchain was Windows 11, MSYS2 UCRT64 GCC 16.1 and CMake 3.31.6, using the pinned dependency sources locally. Both Release and Debug passed CTest. The Visual Studio commands above are provided for MSVC users. For a single-configuration MinGW generator, use a separate directory per build type.

```powershell
cmake -S . -B build/release -G "MinGW Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --parallel 4
ctest --test-dir build/release -C Release --output-on-failure
.\build\release\dispatch_cli.exe --from N16 --to N10 --compare
.\build\release\dispatch_gui.exe
```

## Four-minute desktop demo

1. Open **Script**, keep the supplied `demo_events.json` path and select **Run script**. This restarts the loaded map at zero. The speed slider goes up to 20×.
2. At 1 s, AMB-1 takes ticket #101 for EE Department. At 25 s, Science Link (E20) closes. The unit finishes Central Avenue and detours through Science Labs.
3. At 30 s, AMB-2 heads to Girls Hostel. At 40 s, ticket #103 waits for an idle unit. At 50 s, a 3× slowdown on E25 sends AMB-2 via Southern Bypass.
4. Around 160 s, AMB-1 finishes service and takes the East Gate ticket. At 200 s, both road edits clear.
5. Reload the original map, select N16 and N10, and enable **Show search**. Choose a row in **Compare**. Use **Play**, **Step**, or the slider to inspect the frontier and heap.
6. Place an incident, resume, then pause while a unit is on a road. Right-click that road to trigger retreat. Undo reopens it and cancels the retreat. Redo restores the block.

| Desktop input | Action |
| --- | --- |
| Left-click a node | Place an incident in the default tool mode |
| Left-click a road | Inspect it or apply the traffic tool |
| Right-click a road | Toggle a block in both directions |
| Shift + right-click | Cycle traffic through 1×, 2× and 3× |
| Drag with left or middle button, scroll, F | Pan, zoom at the cursor, fit the network |
| Space, Ctrl+Z, Ctrl+Y | Pause or resume, undo, redo |

## Reference route

Security Office (N16) to Girls Hostel (N10) on the unmodified map gives the following results. Expansion counts include the goal.

| Algorithm | Time | Expanded | Peak heap |
| --- | ---: | ---: | ---: |
| Dijkstra | 112.5 s | 16 | 6 |
| A* Euclidean | 112.5 s | 10 | 8 |
| A* Manhattan | 117.1 s | 9 | 9 |

Travel time is `length_m / (speed_kmh / 3.6) * traffic`. Blocked roads are excluded. The Euclidean estimate divides straight-line distance by the maximum speed. Manhattan distance can overestimate travel time on diagonal roads and is offered for comparison only.

## Implementation and tests

- `src/core/` contains the adjacency list, indexed binary heap, linear-probing hash map, circular queue, stack and pathfinding. The heap orders by estimated total time, heuristic and node ID.
- `src/sim/` owns the clock, vehicles, FIFO dispatch, road edits and JSON loaders. A unit replans from its next endpoint. Blocking its current edge sends it back to the start. A stranded unit waits for a graph change. Script events bypass undo history.
- `src/ui/` and `apps/` contain the desktop interface and CLI. The comparison table reports the median of 50 runs without tracing.
- `tests/` contains six Catch2 source files. CTest runs the combined `dsa_tests` executable. The 28 test cases cover randomized containers, all-pairs checks, invalid JSON, rerouting, demo playback and 6,000 simulated editing ticks.

## Browser demo

The static frontend uses the campus JSON and a JavaScript implementation of the same heap ordering and search rules. Select endpoints, compare algorithms, replay the search, or use **Block** and **Traffic** on a road. In **Route** mode, click a node to set the destination or Shift-click to set the start. The complete ambulance simulation and event scripts run in the desktop app.

Run these commands from the project root with Node.js 20 or newer and Python 3 for the local file server.

```powershell
node web/test.mjs
node web/build.mjs
python -m http.server 8080 --directory dist
```

Open [localhost on port 8080](http://localhost:8080). Vercel runs the web tests and build from the repository root and serves only `dist/`. The demo has no API server or database.

## License and attribution

Sher Khan licenses the original Campus Dispatch software, documentation and project data under the [MIT License](LICENSE). You may use, modify and redistribute the software, including commercially. Keep the copyright and permission notices with copies or substantial portions of the software.

Third-party components retain their own terms. See [third-party notices](THIRD_PARTY_NOTICES.md) for the dependency licenses. When packaging the desktop app, include `LICENSE`, `THIRD_PARTY_NOTICES.md`, `licenses/` and the applicable runtime notices alongside the executables. The web build includes the same project license as `LICENSE.txt`.

For academic use, [CITATION.cff](CITATION.cff) provides a suggested citation. Citation is optional under the MIT License.
