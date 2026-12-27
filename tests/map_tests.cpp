#include "sampe/assets/map.hpp"
#include <windows.h>
#include <fstream>
#include <array>

int main() {
    namespace fs = std::filesystem;
    using sampe::assets::validate_maps;
    const auto dir = fs::current_path() / ("maps-" + std::to_string(GetCurrentProcessId()));
    if (!fs::create_directory(dir)) return 1;
    struct Cleanup {
        fs::path path;
        ~Cleanup() { std::error_code ec; fs::remove_all(path, ec); }
    } cleanup{dir};
    std::array files{dir/"a.ide",dir/"b.ide",dir/"c.ipl"};
    std::ofstream(files[0]) << "objs\n1,one,tex,100,0\nend\n";
    std::ofstream(files[1]) << "objs\n2,two,tex,100,0\nend\n";
    auto write = [&](std::string x,int lod) {
        std::ofstream(files[2]) << "inst\n1,one,0," << x << ",0,0,0,0,0,1,1\n2,two,0,0,0,0,0,0,0,1," << lod << "\nend";
    };
    write("1.2",-1);
    if (validate_maps(files).records != 4) return 2;
    write("nan",-1);
    if (validate_maps(files).ok()) return 3;
    write("0",0);
    if (validate_maps(files).ok()) return 4;
    write("0",2);
    if (validate_maps(files).ok()) return 5;
    write("0",-1);
    std::ofstream(files[1]) << "objs\n1,three,tex,100,0\nend\n";
    if (validate_maps(files).ok()) return 6;
    std::ofstream(files[1]) << "objs\n1\nend\n";
    if (validate_maps(files).ok()) return 7;
    std::ofstream(files[1]) << "objs\n" << std::string(5000,'a');
    return validate_maps(files).ok() ? 8 : 0;
}
