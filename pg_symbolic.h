// PoneglyphBrain - deterministic tool guard. Exact facts (file hashes, PE headers, ini values) always come from real checks, never from guessing.
#pragma once
#include <string>
namespace pgbrain {
struct ToolResult { bool handled=false; std::string tool; std::string text; std::string usedPath; };
// What the app already knows, so "my game" / "my config" / "that file" can be understood.
struct ToolContext { std::string gameExe, config, lastPath; };
// Looks at the question; when it asks for a hash, a PE header or an ini value it runs the real check (read-only) and returns the verified answer.
ToolResult runSymbolic(const std::string& prompt,const ToolContext* ctx=nullptr);
}
