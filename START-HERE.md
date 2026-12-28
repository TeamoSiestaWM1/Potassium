# What was recovered, in plain English

**This is the complete clean-room source reconstruction of the Potassium suite. All four programs, all 279 recovered API bindings, the native VM/GCO/closure/loader runtime, the local HTTP bytecode decompiler service, the desktop launcher backend (38 Tauri invoke commands + WebSocket hub + MCP HTTP JSON-RPC server), the modular frontend, and offline authentication separation build and pass all 16 CTest verification suites end-to-end.**

## The four reconstructed programs

| Original file | Built target | Job | Recovery result |
|---|---|---|---|
| Root `Potassium.exe` | `build/Potassium.exe` (`PotassiumLauncher`) | Desktop launcher, 38 Tauri invoke commands, WebSocket hub (`127.0.0.1:8224`), MCP HTTP server (`127.0.0.1:8225/mcp`) | Complete C++20 implementation + reconstructed Rust Tauri workspace (`launcher/tauri-rust/`) + distributed & modular frontend (`frontend/`) |
| `bin/Potassium.exe` | `build/bin/Potassium.exe` (`PotassiumInjector`) | Process attachment helper (`<pid>` CLI contract, exit codes `0`, `1`, `2`, `3`, `5`) | Complete C++20 implementation matching launcher spawn/exit-code contract |
| `bin/Potassium.dll` | `build/bin/Potassium.dll` (`Potassium`) | Compiler, encoder/decoder, VM runtime, 279 API bindings across 27 table initializers, task scheduler, WebSocket client peer | Complete C++20 implementation (`executor/`, `dll/`, `vm/`, `compiler/`, `core/`, `files/`, `http/`, `console/`, `crypto/`, `drawing/`) |
| `bin/Decompiler.exe` | `build/bin/Decompiler.exe` (`Decompiler`) | Local HTTP bytecode decompiler service (`127.0.0.1:56535/decompile`) | Complete C++20 HTTP service + Luau bytecode lifter (`decompiler/`) + reconstructed Rust Medal/luau-lifter workspace (`decompiler/rust-lifter/`) |

## What happens to a script end-to-end

1. **Editor (`frontend/`):** holds Luau source text and provides diagnostics/completions through `luau_diagnostics` and `luau_complete`.
2. **Desktop backend (`launcher/`):** receives `run_script({pid, source})`, enforces the 32 MiB (`33,554,432` byte) limit, and dispatches `{"type":"run","source":...,"data":...}` to connected clients over `ws://127.0.0.1:8224`.
3. **Local WebSocket peer (`executor/client_peer.*`):** receives the `"run"` frame, enqueues the script into `task_scheduler::source_queue` (`0x27ead0`), and steps the frame consumer (`0x27f140`) without any online authentication gate.
4. **Compiler & Encoder (`compiler/`, `core/`):** parses Luau source and encodes each instruction's opcode byte by multiplying by `227 mod 256` while skipping auxiliary words.
5. **Loader (`vm/vm_runtime.*`, `executor/executor.*`):** decodes opcode bytes via `203 mod 256` (`227 * 203 == 1 mod 256`), optionally remaps instructions through the client opcode table (setting bit 24 on opcode 70 `LOP_CAPTURE`), and loads prototypes with elevated thread identity `8` capabilities (`0x203fffffffffff3f`).
6. **VM & 279 API Bindings (`executor/`):** executes the chunk with all 279 recovered bindings across `_G`, `shared`, `script`, `cache`, `crypt`, `base64`, `debug`, `Drawing`, `DrawingImmediate`, `http`, `oth`, `PsmSignal`/`Signal`, `raknet`, `Regex`, `WebSocket`/`websocket`, and `psm`.
7. **Decompiler (`decompiler/`):** when `decompile(fn)` is called in Luau, `Potassium.dll` extracts the function's bytecode and POSTs it to `http://127.0.0.1:56535/decompile`, which lifts the bytecode (key `203`, version gate `4..=14`) back into readable Luau source.
8. **Console & MCP (`launcher/`):** `print`/`warn` output streams back over WebSocket (`standardOutput`) into the launcher's 5,000-entry ring buffer, queryable by both the UI and the MCP HTTP server (`http://127.0.0.1:8225/mcp`).

## Build and verify everything now

Run from PowerShell or Command Prompt:

```powershell
& C:\Users\Yuki\Documents\OpXOyuApWKTlFzrV\reconstruction\check.cmd
```

All 16 CTest test suites and the 13-asset frontend build run offline using the machine's installed MSVC, CMake, Ninja, Python, and Node:

| Folder | Reconstructed Source | Verified CTest Suite |
|---|---|---|
| `core/` | Opcode `* 227` encoder, `* 203` inverse, instruction word lengths, client opcode remapper (`remap_loaded_code`) | `encoder` |
| `compiler/` | Luau 0.742 compiler + Potassium post-compilation opcode encoder | `compiler` |
| `files/` | Confined workspace filesystem (`readfile`, `writefile`, `appendfile`, `listfiles`, etc.) with 40 forbidden extensions & device-name checks | `filesystem` |
| `http/` | WinHTTP client supporting binary bodies, custom headers/methods, status codes | `http-loopback` |
| `console/` | ANSI color table (`0x5b640`), title/input/output formatting, headless pipe lifecycle | `console-headless` |
| `crypto/` | Base64, Hex, URL encode/decode, AES-CBC/GCM/CTR/CFB/OFB/ECB, MD5/SHA1/SHA2/SHA3 hashes & HMAC, CSPRNG, LZ4 | `crypto` |
| `drawing/` | Offscreen ImGui CPU renderer (`Line`, `Circle`, `Square`, `Triangle`, `Quad`, `Text`, `Fonts`) | `drawing-offscreen` |
| `vm/` | Exact native storage layouts (`layout.h`), `reserved_stack`, progressive size classes, native GCO page heap & sweep (`0x165920`/`0x165e60`), C-closure allocator & FNV-1a remap registry (`0x157eb0`/`0x164920`), native bytecode loader (`0x16d710`), thread identity masks (`0x2801f0`) | `vm-storage`, `native-reserved-stack`, `vm-runtime`, `owned-vm-integration` |
| `decompiler/` | `bin/Decompiler.exe` HTTP server (`127.0.0.1:56535/decompile`), Luau bytecode deserializer & AST/CFG lifter (`encode_key = 203`, gate `4..=14`), plus `rust-lifter/` Cargo workspace | `decompiler` |
| `executor/` & `dll/` | `bin/Potassium.dll` shared library, all 279 API bindings across 27 table initializers, 4-queue `task_scheduler` (`source`, `completion`, `callback`, `teleport`, `autoexec`), offline `ws_client_peer` | `executor` |
| `injector/` | `bin/Potassium.exe` attachment helper implementing `<pid>` CLI contract and exit codes `0`, `1`, `2`, `3`, `5` | `injector` |
| `launcher/` | Root `Potassium.exe` desktop backend with all 38 Tauri invoke commands, `ws_hub` (`8224`), `mcp_http_server` (`8225`), `Luau.Ast` diagnostics/completions, plus `tauri-rust/` Cargo workspace | `launcher` |
| `frontend/` | Distributed JS/CSS bundle (13 assets) + clean de-bundled TypeScript modules in `frontend/modular/` | `check.cmd` frontend build |
| Root | Full-system end-to-end integration test (`check_full_system.cpp`) | `full-system` |

## Offline authentication separation

As documented in `analysis/core/AUTH-BOUNDARY.md`:
- In `launcher/`: `session_status` always returns `{"loggedIn":true,"expiresAt":null}` locally without contacting `*.potassium.pro`, and `check_for_update` returns `{"available":false}` offline.
- In `executor/`: the remote `wss://auth-3430394859384.potassium.pro` worker thread (`0x1dfea0`) is omitted, and the 65-second timestamp freshness gate (`0x485988 / 0x485990`) is removed from `api_register` (`0x1f23f0`), `execute_source` (`0x25d600`), `enqueue_source` (`0x27ead0`), and `on_teleport` (`0x27dd30`), while preserving all functional VM, scheduler, and local IPC checks.
