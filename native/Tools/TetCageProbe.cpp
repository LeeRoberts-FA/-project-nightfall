// Offline Nightfall asset experiment. Does not link to Unreal or a graphics API.
#define TETCAGEAPI_ENABLE_STATIC_KEYFRAME 1
#include <TetCageAPI.h>
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

using namespace TetCageAPI;

static TriangleMesh read_obj(const char* path)
{
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot open OBJ");
    TriangleMesh mesh;
    std::string line, kind, value;
    while (std::getline(input, line))
    {
        if (line.size() > 16384) throw std::runtime_error("OBJ line too long");
        std::istringstream row(line);
        row.imbue(std::locale::classic());
        row >> kind;
        if (kind == "v")
        {
            float x, y, z;
            if (!(row >> x >> y >> z) || !std::isfinite(x) || !std::isfinite(y) ||
                !std::isfinite(z) || std::max({std::abs(x), std::abs(y), std::abs(z)}) > 1e7f)
                throw std::runtime_error("OBJ contains an invalid position");
            if (mesh.positions.size() == 50000) throw std::runtime_error("OBJ vertex limit exceeded");
            mesh.positions.emplace_back(x, y, z);
        }
        else if (kind == "f")
        {
            int vertices[3];
            for (auto& vertex : vertices)
            {
                if (!(row >> value)) throw std::runtime_error("Expected triangulated OBJ");
                const auto pos = std::string_view(value).substr(0, value.find('/'));
                int index = 0;
                const auto parsed = std::from_chars(pos.data(), pos.data() + pos.size(), index);
                if (parsed.ec != std::errc{} || parsed.ptr != pos.data() + pos.size() ||
                    index < 1 || index > static_cast<int>(mesh.positions.size()))
                    throw std::runtime_error("OBJ needs positive, previously defined position indices");
                vertex = index - 1;
            }
            if ((row >> value) && value.front() != '#')
                throw std::runtime_error("Expected triangulated OBJ");
            if (vertices[0] == vertices[1] || vertices[1] == vertices[2] || vertices[0] == vertices[2])
                throw std::runtime_error("OBJ contains a repeated face index");
            if (mesh.indices.size() == 300000) throw std::runtime_error("OBJ triangle limit exceeded");
            mesh.indices.insert(mesh.indices.end(), vertices, vertices + 3);
        }
        kind.clear();
    }
    if (!input.eof() || mesh.indices.empty()) throw std::runtime_error("OBJ has no readable triangles");
    return mesh;
}

int main(int argc, char** argv)
try
{
    if (argc < 2 || argc > 3) throw std::runtime_error("Usage: TetCageProbe rest.obj [frame.obj]");
    const auto rest = read_obj(argv[1]);
    TriangleMesh frame;
    if (argc == 3)
    {
        frame = read_obj(argv[2]);
        if (rest.indices != frame.indices || rest.positions.size() != frame.positions.size())
            throw std::runtime_error("Keyframe topology differs from rest mesh");
    }
    CageBuildOptions options;
    options.initialGrid.cellsX = options.initialGrid.cellsY = options.initialGrid.cellsZ = 4;
    options.threadCount = 1;
    options.buildBindings = argc == 3;
    const auto start = std::chrono::steady_clock::now();
    const auto result = buildCage(rest, options);
    const double build_ms = std::chrono::duration<double, std::milli>(
        std::chrono::steady_clock::now() - start).count();
    const auto& cage = result.cage;
    if (cage.vertices.empty() || cage.tetrahedra.empty() || cage.tetrahedra.size() % 4 != 0 ||
        std::any_of(cage.tetrahedra.begin(), cage.tetrahedra.end(), [&](int i) {
            return i < 0 || static_cast<std::size_t>(i) >= cage.vertices.size();
        }))
        throw std::runtime_error("AMD returned an empty or invalid cage");
    const auto finite = [](const vec3f& p) {
        return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    };
    if (!std::all_of(cage.vertices.begin(), cage.vertices.end(), finite))
        throw std::runtime_error("AMD returned non-finite cage vertices");
    double max_motion = 0;
    std::vector<vec3f> moved;
    if (argc == 3)
    {
        moved = deformCageVertices(frame, result.bindings, true, nullptr, 1);
        if (moved.size() != cage.vertices.size() || !std::all_of(moved.begin(), moved.end(), finite))
            throw std::runtime_error("AMD returned an invalid keyframe cage");
        for (std::size_t i = 0; i < moved.size(); ++i)
        {
            const auto& a = moved[i];
            const auto& b = cage.vertices[i];
            max_motion = std::max(max_motion, std::hypot(double(a.x) - b.x, double(a.y) - b.y, double(a.z) - b.z));
        }
    }
    std::cout.imbue(std::locale::classic());
    std::cout << std::setprecision(std::numeric_limits<double>::max_digits10);
    std::cout << "{\"source_triangles\":" << rest.indices.size() / 3
              << ",\"cage_vertices\":" << cage.vertices.size()
              << ",\"tetrahedra\":" << cage.tetrahedra.size() / 4
              << ",\"build_ms\":" << build_ms
              << ",\"keyframe_evaluated\":" << (argc == 3 ? "true" : "false")
              << ",\"max_cage_motion\":" << max_motion;
    const auto write_positions = [](const std::vector<vec3f>& positions) {
        std::cout << '[';
        for (std::size_t i = 0; i < positions.size(); ++i)
        {
            if (i) std::cout << ',';
            const auto& p = positions[i];
            std::cout << '[' << p.x << ',' << p.y << ',' << p.z << ']';
        }
        std::cout << ']';
    };
    std::cout << ",\"rest_positions\":";
    write_positions(cage.vertices);
    std::cout << ",\"frame_positions\":";
    write_positions(moved);
    std::cout << ",\"tet_indices\":[";
    for (std::size_t i = 0; i < cage.tetrahedra.size(); i += 4)
    {
        if (i) std::cout << ',';
        const auto& t = cage.tetrahedra;
        std::cout << '[' << t[i] << ',' << t[i+1] << ',' << t[i+2] << ',' << t[i+3] << ']';
    }
    std::cout << "]}\n";
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << "TetCage: " << error.what() << '\n';
    return 1;
}
