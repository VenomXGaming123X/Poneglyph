// Poneglyph - update decisions from a manifest. A release the publisher has pulled is never offered.
#pragma once
#include <string>
#include <vector>
namespace pg {
struct Release { std::string version, url, sha256; bool pulled=false; };
bool parseReleaseManifest(const std::string& jsonText,std::vector<Release>& out,std::string* error=nullptr);   // {"releases":[{"version","url","sha256","pulled"}],"pulled":["1.1.5"]}
int compareVersions(const std::string& a,const std::string& b);                                                 // <0, 0, >0 ; "1.2.0-beta" is older than "1.2.0"
const Release* chooseUpdate(const std::vector<Release>& releases,const std::string& currentVersion);            // newest release newer than current that is not pulled and has an https url and a SHA-256
}
