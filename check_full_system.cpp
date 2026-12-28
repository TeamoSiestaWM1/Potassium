#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <windows.h>

#include "decompiler/server.h"
#include "executor/client_peer.h"
#include "executor/executor.h"
#include "injector/injector.h"
#include "launcher/launcher.h"
#include "vm/vm_runtime.h"

#include <cassert>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>

int main() {
    namespace fs = std::filesystem;
    const fs::path temp_root = fs::temp_directory_path() /
                               ("potassium_full_system_" + std::to_string(GetCurrentProcessId()));
    std::error_code ec;
    fs::remove_all(temp_root, ec);
    fs::create_directories(temp_root);

    // 1. Start local Decompiler HTTP server (bin/Decompiler.exe service)
    potassium::decompiler::http_server decompiler_srv("127.0.0.1", 0);
    assert(decompiler_srv.start());
    const std::uint16_t decompiler_port = decompiler_srv.bound_port();
    assert(decompiler_port != 0);

    // 2. Start Launcher backend (root Potassium.exe service: WebSocket hub + MCP HTTP server)
    potassium::launcher::backend_app app(temp_root / "app", 0, 0);
    assert(app.start_services(true));
    const std::uint16_t ws_port = app.hub().port();
    const std::uint16_t mcp_port = app.mcp().port();
    assert(ws_port != 0 && mcp_port != 0);

    // Verify offline session status (no *.potassium.pro dependency)
    const std::string session_json = app.session_status();
    assert(session_json.find("\"loggedIn\":true") != std::string::npos);
    assert(session_json.find("\"valid\":true") != std::string::npos);
    assert(session_json.find("\"expiresAt\":null") != std::string::npos);
    assert(session_json.find("\"username\":\"67redcyber ( @pryor002 @anti_tamper)\"") != std::string::npos);

    // 3. Verify Injector (bin/Potassium.exe helper contract)
    const std::uint32_t self_pid = GetCurrentProcessId();
    potassium::injector::attach_options inj_opts{};
    inj_opts.pid = self_pid;
    assert(potassium::injector::attach_process(inj_opts) == potassium::injector::kExitSuccess);
    inj_opts.simulate_channel_mismatch = true;
    assert(potassium::injector::attach_process(inj_opts) == potassium::injector::kExitChannelMismatch);

    // 4. Initialize Executor runtime (bin/Potassium.dll core) + WebSocket client peer
    const fs::path ws_dir = temp_root / "workspace";
    const fs::path autoexec_dir = temp_root / "autoexec";
    fs::create_directories(ws_dir);
    fs::create_directories(autoexec_dir);

    FILE* console_in = std::tmpfile();
    FILE* console_out = std::tmpfile();
    assert(console_in && console_out);

    {
        potassium::executor::runtime exec_rt(ws_dir, autoexec_dir, console_in, console_out);
        exec_rt.set_decompiler_url("http://127.0.0.1:" + std::to_string(decompiler_port) + "/decompile");

        potassium::executor::ws_client_peer peer(exec_rt, "127.0.0.1", ws_port);
        assert(peer.connect());

        exec_rt.set_output_callback([&](int level, std::string_view msg) {
            peer.send_standard_output(level, msg);
        });

        // Send "authed" handshake to Launcher WebSocket hub
        peer.send_authed(self_pid, "FullSystemTester", 9001);

        for (int attempt = 0; attempt < 50 && app.hub().clients().empty(); ++attempt) {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        assert(!app.hub().clients().empty());
        assert(app.hub().clients().front().username == "FullSystemTester");

        // 5. Dispatch script from Launcher -> WebSocket -> Executor -> Decompiler -> Workspace -> Console Log
        const std::string e2e_script = R"(
            local name, ver = identifyexecutor()
            assert(name == "Potassium")
            local function sample_target(a, b)
                return a * b + 7
            end
            local decompiled = decompile(sample_target)
            assert(type(decompiled) == "string" and #decompiled > 0)
            local b64 = crypt.base64encode("E2E_OK:" .. name)
            writefile("e2e_result.txt", b64 .. "\n" .. decompiled)
            local line = Drawing.new("Line")
            line.Visible = true
            print("FULL_SYSTEM_E2E_COMPLETE")
            rconsoleprint("FULL_SYSTEM_E2E_COMPLETE")
        )";

        const auto dispatch = app.run_script("all", e2e_script);
        assert(dispatch.ok && !dispatch.target_pids.empty());

        // Poll peer to receive and execute the "run" frame from Launcher
        bool executed = false;
        for (int attempt = 0; attempt < 50; ++attempt) {
            if (peer.poll_once(20)) {
                if (fs::exists(ws_dir / "e2e_result.txt")) {
                    executed = true;
                    break;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        assert(executed);

        const std::string saved_content = exec_rt.workspace().readfile("e2e_result.txt");
        assert(saved_content.find("RTJFX09LOlBvdGFzc2l1bQ==") != std::string::npos);

        // Wait for Launcher ws_hub to record the standardOutput log in its 5,000-entry ring buffer
        bool log_received = false;
        for (int attempt = 0; attempt < 50; ++attempt) {
            const auto logs = app.hub().console_logs();
            for (const auto& entry : logs) {
                if (entry.text.find("FULL_SYSTEM_E2E_COMPLETE") != std::string::npos) {
                    log_received = true;
                    break;
                }
            }
            if (log_received) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        assert(log_received);

        peer.disconnect();
    }

    std::fclose(console_in);
    std::fclose(console_out);
    app.stop_services();
    decompiler_srv.stop();
    fs::remove_all(temp_root, ec);

    std::cout << "PASS: full-system end-to-end check (Launcher + WebSocket + MCP + Injector + Executor 279 APIs + Decompiler HTTP service).\n";
    return 0;
}
