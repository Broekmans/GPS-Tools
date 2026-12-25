// Saved routes as text, GpsTools-routes.txt next to the plugin. Easy to read and to change by hand:
//   route: US-183 - Guardia Brothers Compound
//   -5961.00, 3799.00, 12.00
//   -1407.00, 144.00, 5.00, icon
// The places in driving order, the last one is the end. icon: on an icon of the game's own map. No game in here, so test/test_router.cpp can use it.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

struct SavedPlace { float x, y, z; bool icon; };
struct SavedRoute { std::string name; std::vector<SavedPlace> places; };

inline std::vector<SavedRoute> parseRoutes(const std::string& text, size_t most) {      // most: places in a route
    std::vector<SavedRoute> out; size_t at = text.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3;
    while (at < text.size()) {
        size_t end = text.find('\n', at); if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at); at = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        size_t from = line.find_first_not_of(" \t"); if (from == std::string::npos || line[from] == '#') continue; line.erase(0, from);
        if (!line.compare(0, 6, "route:")) { from = line.find_first_not_of(" \t", 6); out.push_back({from == std::string::npos ? "Route" : line.substr(from, 80), {}}); continue; }
        SavedPlace p{}; char what[8] = ""; if (out.empty() || sscanf(line.c_str(), "%f , %f , %f , %7[a-z]", &p.x, &p.y, &p.z, what) < 3) continue;
        if (!(std::fabs(p.x) < 30000 && std::fabs(p.y) < 30000 && std::fabs(p.z) < 5000) || out.back().places.size() >= most) continue;
        p.icon = !strcmp(what, "icon"); out.back().places.push_back(p);
    }
    for (size_t i = 0; i < out.size();) if (out[i].places.empty()) out.erase(out.begin() + i); else i++;
    return out;
}
inline std::string routesText(const std::vector<SavedRoute>& all) {
    std::string t = "# Routes saved with GPS Tools. A route has a name and its places in driving order: x, y, height. The last place is the end.\r\n# You can change the names here. Deleting this file deletes the saved routes.\r\n";
    for (const SavedRoute& r : all) { t += "\r\nroute: " + r.name + "\r\n"; char p[96]; for (const SavedPlace& q : r.places) { snprintf(p, sizeof p, "%.2f, %.2f, %.2f%s\r\n", q.x, q.y, q.z, q.icon ? ", icon" : ""); t += p; } }
    return t;
}
inline std::string cleanName(std::string t, size_t most) {      // fit for the file and for a message to the script: one line, no quotes
    std::string o; for (char c : t) if (uint8_t(c) >= 32 && c != '"' && c != '\\' && c != '|') o += c;
    if (o.size() > most) { o.resize(most); while (!o.empty() && (uint8_t(o.back()) & 0xC0) == 0x80) o.pop_back(); if (!o.empty() && uint8_t(o.back()) >= 0xC0) o.pop_back(); }
    while (!o.empty() && o.back() == ' ') o.pop_back(); const size_t from = o.find_first_not_of(' '); return from == std::string::npos ? "" : o.substr(from);
}
inline bool sameRoute(const SavedRoute& a, const SavedRoute& b) {
    if (a.places.size() != b.places.size()) return false;
    for (size_t i = 0; i < a.places.size(); i++) if (std::hypot(a.places[i].x - b.places[i].x, a.places[i].y - b.places[i].y) > 2) return false;
    return true;
}
inline std::string routeName(const std::string& first, const std::string& end, size_t number) {      // from the names of its first stop and its end, empty when not known
    if (first.empty() && end.empty()) return "Route " + std::to_string(number);
    return first.empty() || first == end ? end.empty() ? first : end : end.empty() ? first : first + " - " + end;
}
