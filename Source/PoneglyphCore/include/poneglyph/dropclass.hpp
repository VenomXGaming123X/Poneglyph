// Poneglyph - decides what a dragged-in file is and where it may go. Read-only.
#pragma once
#include <filesystem>
#include <string>
namespace pg {
enum class DropKind { Addon, ReShadePreset, Shader, ShaderHeader, Archive, UnsupportedArchive, ProxyDll, Program, Config, Unknown };
struct DropInfo { DropKind kind=DropKind::Unknown; bool installable=false; std::string target; std::string reason; };   // target: folder name inside the game's Poneglyph folders
DropInfo classifyDrop(const std::filesystem::path& file);
}
