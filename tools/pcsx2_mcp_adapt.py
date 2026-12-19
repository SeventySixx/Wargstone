# Local adaptations to the PCSX2-MCP patch (commit 8f9bf45) for PCSX2 v2.8.2.
# Usage: copy DebugServer.cpp/.h into pcsx2/DebugTools/, then:
#   py -3.11 tools/pcsx2_mcp_adapt.py <PCSX2 source>
import pathlib, sys

root = pathlib.Path(sys.argv[1])

def sub(rel, old, new, count=1):
    p = root / rel
    s = p.read_text(encoding="utf-8")
    assert s.count(old) == count, (rel, old, s.count(old))
    p.write_text(s.replace(old, new), encoding="utf-8")

d = "pcsx2/DebugTools/DebugServer.cpp"
sub(d, '#include "DebugServer.h"\n', '#include "DebugServer.h"\n#include "Host.h"\n#include "VMManager.h"\n#include <unordered_map>\n#include <chrono>\n')
# step and step_over wait for the stop: only the start goes on the CPU thread.
sub(d, """			CBreakPoints::AddBreakPoint(getBpCpu(cpuName), nextPc, true, true, true);
			cpu->resumeCpu();
""", """			Host::RunOnCPUThread([&] {
				CBreakPoints::AddBreakPoint(getBpCpu(cpuName), nextPc, true, true, true);
				cpu->resumeCpu();
			}, true);
""")
sub(d, """			CBreakPoints::AddBreakPoint(getBpCpu(cpuName), bpAddr, true, true, true);
			cpu->resumeCpu();
""", """			Host::RunOnCPUThread([&] {
				CBreakPoints::AddBreakPoint(getBpCpu(cpuName), bpAddr, true, true, true);
				cpu->resumeCpu();
			}, true);
""")
sub(d, """				std::string response = handleCommand(line);
""", """				// JSON objects only: closes, for example, the HTTP requests of a browser.
				if (line[0] != '{')
				{
					CLOSE_SOCKET(clientSock);
					return;
				}

				std::string response = dispatchCommand(line);
""")
sub(d, """	static void clientHandler(socket_t clientSock)
""", """	// Runs the commands on the CPU thread, as the PCSX2 debugger does.
	static std::string dispatchCommand(const std::string& line)
	{
		const std::string cmd = getStr(parseJsonObject(line), "cmd");
		std::string response;
		bool hasVm = false;
		Host::RunOnCPUThread([&] {
			hasVm = VMManager::HasValidVM();
			if (hasVm && cmd != "step" && cmd != "step_over")
				response = handleCommand(line);
		}, true);
		if (!hasVm)
			return "{\\"ok\\":false,\\"error\\":\\"No game running\\"}";
		if (cmd == "step" || cmd == "step_over")
			response = handleCommand(line);
		return response;
	}

	static void clientHandler(socket_t clientSock)
""")

c = "pcsx2/CMakeLists.txt"
sub(c, "\tDebugTools/Breakpoints.cpp\n", "\tDebugTools/Breakpoints.cpp\n\tDebugTools/DebugServer.cpp\n")
sub(c, "\tDebugTools/Breakpoints.h\n", "\tDebugTools/Breakpoints.h\n\tDebugTools/DebugServer.h\n")

v = "pcsx2/VMManager.cpp"
sub(v, '#include "Counters.h"\n', '#include "Counters.h"\n#include "DebugTools/DebugServer.h"\n')
sub(v, "\tReloadPINE();\n\n\tif (EmuConfig.EnableDiscordPresence)", "\tReloadPINE();\n\tDebugServer::Start();\n\n\tif (EmuConfig.EnableDiscordPresence)")
sub(v, "\tPINEServer::Deinitialize();\n\n\tAchievements::Shutdown(false);", "\tDebugServer::Stop();\n\tPINEServer::Deinitialize();\n\n\tAchievements::Shutdown(false);")
print("ok")

# PCSX2 v2.8.2 APIs different from those used by the original patch.
p = root / d
s = p.read_text(encoding="utf-8")
s = s.replace("#define WIN32_LEAN_AND_MEAN\n", "#ifndef WIN32_LEAN_AND_MEAN\n#define WIN32_LEAN_AND_MEAN\n#endif\n#define NOMINMAX\n")
for name in ("read8", "read32", "write8"):
    s = s.replace("cpu->" + name + "(", "cpu->" + name.capitalize() + "(")
s = s.replace(", valid);", ", &valid);")
p.write_text(s, encoding="utf-8")
s = p.read_text(encoding="utf-8")
s = "\n".join(l for l in s.split("\n") if "threadStackTop" not in l or "Walk(" in l)
s = s.replace("threadEntry, threadStackTop)", "threadEntry)")
p.write_text(s, encoding="utf-8")
print("api ok")
