# Potassium Executor — Complete Source Reconstruction

This directory contains the complete, self-contained C++20, Rust, and TypeScript/JavaScript source reconstruction of the Potassium package (`Potassium.exe`, `bin/Potassium.dll`, `bin/Decompiler.exe`, and `bin/Potassium.exe`), along with pinned public dependencies (`third_party/luau`, `cryptopp`, `lz4`, `imgui`) and automated verification suites.

Start with [START-HERE.md](START-HERE.md) for the architecture walkthrough and [STATUS.md](STATUS.md) for the completion ledger.

## Reconstructed Components & Verification Suites

| Component | Source Files | Built Target / CTest Suite |
|---|---|---|
| Exact-build opcode encoder & remapper | `core/encoder.h`, `core/encoder.cpp` | `encoder` (`encoder-check.exe`) |
| Luau compiler + `* 227` opcode encoder | `compiler/compiler.h`, `compiler/compiler.cpp` | `compiler` (`compiler-check.exe`) |
| Confined workspace filesystem | `files/workspace.h`, `files/workspace.cpp` | `filesystem` (`files-check.exe`) |
| Native VM storage layouts | `vm/layout.h`, `vm/check_layout.cpp` | `vm-storage` (`vm-layout-check.exe`) |
| Native reserved-stack API | `vm/reserved_stack.h`, `vm/reserved_stack.cpp` | `native-reserved-stack` (`native-stack-check.exe`) |
| Native GCO page heap, C-closures, bytecode loader & thread identity masks | `vm/vm_runtime.h`, `vm/vm_runtime.cpp` | `vm-runtime` (`vm-runtime-check.exe`) |
| Owned VM compiler + filesystem integration | `check_integration.cpp` | `owned-vm-integration` (`integration-check.exe`) |
| WinHTTP client backend | `http/http.h`, `http/http.cpp` | `http-loopback` (`http-check.exe`) |
| Console ANSI & pipe backend | `console/console.h`, `console/console.cpp` | `console-headless` (`console-check.exe`) |
| Crypto++, Base64, Hash/HMAC, AES, CSPRNG, LZ4 | `crypto/crypto.h`, `crypto/crypto.cpp` | `crypto` (`crypto-check.exe`) |
| Offscreen ImGui Drawing engine | `drawing/drawing.hpp`, `drawing/drawing.cpp` | `drawing-offscreen` (`drawing-check.exe`) |
| Local HTTP bytecode decompiler (`bin/Decompiler.exe`) | `decompiler/decompiler.*`, `decompiler/server.*`, `decompiler/main.cpp`, `decompiler/rust-lifter/` | `bin/Decompiler.exe`, `decompiler` (`decompiler-check.exe`) |
| Core execution engine & 279 API bindings (`bin/Potassium.dll`) | `executor/executor.*`, `executor/scheduler.*`, `executor/client_peer.*`, `dll/dllmain.cpp` | `bin/Potassium.dll`, `executor` (`executor-check.exe`) |
| Attachment helper (`bin/Potassium.exe`) | `injector/injector.*`, `injector/main.cpp` | `bin/Potassium.exe`, `injector` (`injector-check.exe`) |
| Desktop launcher (`Potassium.exe`) | `launcher/launcher.*`, `launcher/ws_server.*`, `launcher/mcp_server.*`, `launcher/main.cpp`, `launcher/tauri-rust/` | `Potassium.exe`, `launcher` (`launcher-check.exe`) |
| Full-system end-to-end integration | `check_full_system.cpp` | `full-system` (`full-system-check.exe`) |
| Distributed & modular frontend | `frontend/src/`, `frontend/modular/` | `check.cmd` (`Frontend built: 13 assets`) |

## Build and Run All Checks

```powershell
& C:\Users\Yuki\Documents\OpXOyuApWKTlFzrV\reconstruction\check.cmd
```
