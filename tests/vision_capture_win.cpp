#include "../src/vision_capture_win.hpp"
#include <future>
#include <chrono>

using namespace paw::vision;
using namespace paw::vision::capture_detail;
using namespace std::chrono_literals;

// Compile and link the production path without invoking it.
Frame captureLinkCheck(unsigned device) {
    return Capture(device).next(0);
}

int main(int argc, char**) {
    if (argc == 2) {
        Watch watch;
        watch.deadline = GetTickCount64() + 100;
        std::thread guard([&] { watch.run(); });
        Sleep(INFINITE); // Simulate stalled inference and no capture progress.
        guard.join();
        return 1;
    }
    BYTE rows[] = {1,2,3,99,4,5,6,99,0,0,0,0,7,8,9,99,10,11,12,99};
    auto a = pack(rows, 12, 2, 2, 10);
    auto b = pack(rows + 12, -12, 2, 2, 11);
    require(a.width == 2 && a.height == 2 && a.stamp == 10);
    require(a.bgr == std::vector<BYTE>({1,2,3,4,5,6,7,8,9,10,11,12}));
    require(b.bgr == std::vector<BYTE>({7,8,9,10,11,12,1,2,3,4,5,6}));
    bool rejected = false;
    try { pack(rows, 4, 2, 2, 0); }
    catch (const std::runtime_error&) { rejected = true; }
    require(rejected);

    Latest latest;
    latest.put(a);
    latest.put(b);
    require(latest.take(0).stamp == 11);
    auto pending = std::async(std::launch::async, [&] { return latest.take(20); });
    latest.put(a);
    require(pending.wait_for(50ms) == std::future_status::timeout);
    b.stamp = 20;
    latest.put(b);
    if (pending.wait_for(2s) != std::future_status::ready) return 2;
    require(pending.get().stamp == 20);

    wchar_t path[32768];
    auto length = GetModuleFileNameW(nullptr, path, 32768);
    require(length && length < 32768);
    wchar_t args[] = L"test stalled";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION child{};
    require(CreateProcessW(path, args, nullptr, nullptr, FALSE, 0, nullptr, nullptr,
                           &startup, &child) != FALSE);
    CloseHandle(child.hThread);
    DWORD code = 0;
    if (WaitForSingleObject(child.hProcess, 5000) == WAIT_OBJECT_0)
        GetExitCodeProcess(child.hProcess, &code);
    else TerminateProcess(child.hProcess, 2);
    CloseHandle(child.hProcess);
    return code == 17 ? 0 : 3;
}
