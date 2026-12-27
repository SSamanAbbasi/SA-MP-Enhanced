#include "sampe/assets/map.hpp"
#include <array>
#include <charconv>
#include <cmath>
#include <fstream>
#include <map>
#include <vector>

namespace sampe::assets {
namespace {
using Text = std::string_view;
Text trim(Text t) {
    const auto start = t.find_first_not_of(" \t\r");
    if (start == Text::npos) return {};
    return t.substr(start, t.find_last_not_of(" \t\r") - start + 1);
}

template<class T>
bool number(Text t, T& out) {
    if (t.empty()) return false;
    const auto end = t.data() + t.size();
    const auto result = std::from_chars(t.data(), end, out);
    return result.ec == std::errc{} && result.ptr == end;
}

struct Link { int next; size_t line; unsigned state{}; };
}

MapReport validate_maps(std::span<const std::filesystem::path> paths) {
    std::map<int, std::pair<size_t,size_t>> ids;
    MapReport result;
    for (size_t index = 0; index < paths.size(); ++index) {
        const auto& path = paths[index];
        const bool ide = !_wcsicmp(path.extension().c_str(), L".ide");
        std::ifstream input(path, std::ios::binary);
        if (!input) return {path, 0, L"Cannot open map"};
        std::vector<Link> links;
        std::array<char,4096> buffer{};
        std::string section;
        size_t line = 0;
        bool recognized = false;
        while (input.getline(buffer.data(), buffer.size())) {
            ++line;
            if (line > 500000) return {path,line,L"Line limit exceeded"};
            const auto length = static_cast<size_t>(input.gcount()) - (input.eof() ? 0 : 1);
            Text row(buffer.data(), length);
            if (row.starts_with("bnry") || row.find('\0') != Text::npos)
                return {path,line,L"Binary map unsupported"};
            row = trim(row.substr(0, row.find('#')));
            if (row.empty()) continue;
            if (row == "end") {
                if (section.empty()) return {path,line,L"Unexpected end"};
                section.clear();
                continue;
            }
            if (section.empty()) {
                section = row;
                recognized |= ide ? row == "objs" || row == "tobj" || row == "anim" : row == "inst";
                continue;
            }
            if (ide ? section != "objs" && section != "tobj" && section != "anim" : section != "inst")
                continue;
            std::array<Text, 12> fields{};
            size_t n = 0;
            while (true) {
                const auto comma = row.find(',');
                if (n == fields.size() || trim(row.substr(0,comma)).empty())
                    return {path,line,L"Empty or excess field"};
                fields[n++] = trim(row.substr(0,comma));
                if (comma == Text::npos) break;
                row.remove_prefix(comma + 1);
            }
            int id{};
            if (!number(fields[0],id) || id < 0) return {path,line,L"Invalid model ID"};
            if (++result.records > 500000) return {path,line,L"Batch record limit exceeded"};
            if (ide) {
                const size_t minimum = section == "objs" ? 5 : section == "anim" ? 6 : 7;
                if (n < minimum) return {path,line,L"Incomplete object definition"};
                auto [it, added] = ids.try_emplace(id,index,line);
                if (!added) {
                    const auto [first,where] = it->second;
                    return {path,line,L"Duplicate model " + std::to_wstring(id) + L" first defined in " +
                        paths[first].wstring() + L" line " + std::to_wstring(where)};
                }
            } else {
                int interior{}, lod{};
                if (n != 11 || !number(fields[2],interior) || !number(fields[10],lod) || lod < -1)
                    return {path,line,L"Invalid SA instance fields"};
                double norm = 0;
                for (size_t k = 3; k < 10; ++k) {
                    float value{};
                    if (!number(fields[k],value) || !std::isfinite(value))
                        return {path,line,L"Invalid coordinate or rotation"};
                    if (k >= 6) norm += static_cast<double>(value) * value;
                }
                if (!norm) return {path,line,L"Zero quaternion"};
                links.push_back({lod,line});
            }
        }
        if (input.bad() || !input.eof()) return {path,line+1,L"Read failure or oversized line"};
        if (!section.empty()) return {path,line,L"Missing section end"};
        if (!recognized) return {path,0,L"No supported sections"};
        // Walk each chain once without recursion. State 1 marks the current traversal.
        for (size_t i = 0; i < links.size(); ++i) {
            int cursor = static_cast<int>(i);
            while (cursor >= 0 && !links[cursor].state) {
                auto& node = links[cursor];
                node.state = 1;
                if (node.next >= static_cast<int>(links.size())) return {path,node.line,L"Missing LOD"};
                cursor = node.next;
            }
            if (cursor >= 0 && links[cursor].state == 1) return {path,links[cursor].line,L"LOD cycle"};
            cursor = static_cast<int>(i);
            while (cursor >= 0 && links[cursor].state == 1) {
                links[cursor].state = 2;
                cursor = links[cursor].next;
            }
        }
    }
    return result;
}
}
