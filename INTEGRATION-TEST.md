# Integration & End-to-End Verification

## 1. Owned VM Integration (`integration-check`)

`check_integration.cpp` links `potassium_compiler`, `potassium_files`, and `Luau.VM`:
- Compiles a Luau script using `potassium::compile`, which encodes every opcode byte with `* 227 mod 256`.
- Decodes the opcode stream back via `* 203 mod 256` (`227 * 203 == 1 mod 256`).
- Loads and runs the script inside a `Luau.VM` state with confined `writefile`, `appendfile`, `readfile`, and `isfile` bindings.

## 2. Full-System End-to-End Verification (`full-system-check`)

`check_full_system.cpp` links and exercises all four reconstructed programs and subsystems simultaneously:
1. **`bin/Decompiler.exe` (`potassium::decompiler::http_server`):** Starts the local HTTP bytecode decompiler service on `127.0.0.1` and serves `POST /decompile` using `rust_lifter_bridge` (`encode_key = 203`, version gate `4..=14`).
2. **Root `Potassium.exe` (`potassium::launcher::backend_app`):** Starts the desktop launcher backend with its RFC 6455 WebSocket hub (`ws_hub`) and MCP HTTP JSON-RPC 2.0 server (`mcp_http_server`), verifying that `session_status` reports `{"loggedIn":true}` offline without contacting `*.potassium.pro`.
3. **`bin/Potassium.exe` (`potassium::injector::attach_process`):** Verifies the attachment helper's `<pid>` CLI contract (exit code `0` for valid local PID, exit code `5` for channel mismatch).
4. **`bin/Potassium.dll` (`potassium::executor::runtime` + `ws_client_peer`):** Initializes the Luau execution engine with all 279 recovered API bindings, connects to the launcher's live WebSocket hub, completes the `authed` handshake, receives a script dispatched via `backend_app::run_script`, executes `identifyexecutor()`, `decompile()` (over live HTTP to `Decompiler`), `crypt.base64encode()`, `writefile()`, `Drawing.new("Line")`, and `print()`, and streams `standardOutput` back over WebSocket into the launcher's 5,000-entry console log ring buffer.

Run both checks via:

```powershell
& C:\Users\Yuki\Documents\OpXOyuApWKTlFzrV\reconstruction\check.cmd
```
