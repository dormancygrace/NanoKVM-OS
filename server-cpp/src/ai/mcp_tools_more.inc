// The tools beyond the Go MCP server's (mcp_tools.inc): written here, in the shape tools/list gives them.

const ToolDef more_tool_defs[] = {
	{"screen_state",
	 R"json({"description":"What the remote display shows, without a picture: a desktop, a Windows stop screen, a text console, a blank screen or a firmware (BIOS/UEFI) screen. A small model on the NanoKVM classifies the screen in well under a second. Use it to tell whether the computer has booted, is in its firmware or has crashed, before spending a screenshot","inputSchema":{"type":"object","additionalProperties":false},"name":"screen_state"})json"},
	{"wait_for_screen",
	 R"json({"description":"Wait until the remote display changes, instead of taking screenshots in a loop. until \"change\": return as soon as the screen differs from now (a window opened, a key press showed). until \"stable\": wait for a change and then until the screen has stopped changing (a page loaded, a boot or an installation step finished). Returns at timeoutMs at the latest and says whether the screen changed; take a screenshot afterwards to see the result","inputSchema":{"type":"object","properties":{"timeoutMs":{"type":"integer","description":"How long to wait at most, in milliseconds; defaults to 10000","minimum":100,"maximum":30000},"until":{"type":"string","description":"change (the default) or stable","enum":["change","stable"]}},"additionalProperties":false},"name":"wait_for_screen"})json"},
	{"host_sensors",
	 R"json({"description":"The remote host's own sensors (temperatures, fan speeds, loads, voltages) as its NanoKVM sensors agent last reported them, with the age of the report. Only when that agent runs on the host","inputSchema":{"type":"object","additionalProperties":false},"name":"host_sensors"})json"},
	{"capture",
	 R"json({"description":"The NanoKVM's capture of the remote display. status: whether the capture is on and whether there is a video signal. start: switch the capture on (screenshots and the video need it). stop: switch it off, which also ends the video for everyone watching","inputSchema":{"type":"object","properties":{"action":{"type":"string","enum":["status","start","stop"]}},"required":["action"],"additionalProperties":false},"name":"capture"})json"},
};
