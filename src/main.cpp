#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <queue>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace {
constexpr int N = 1, E = 2, S = 4, W = 8;
constexpr std::array<int, 4> DX{0, 1, 0, -1};
constexpr std::array<int, 4> DY{-1, 0, 1, 0};
constexpr std::array<int, 4> BIT{N, E, S, W};
constexpr std::array<int, 4> OPP{S, W, N, E};

struct Options {
    int width = 51;  // exact exported map width
    int height = 51; // exact exported map height
    int count = 1;
    int braid = 0;
    int roomDensity = 25;
    int roomMin = 2;
    int roomMax = 5;
    std::uint64_t seed = 1;
    std::string algorithm = "dfs";
    std::string exitSide = "any";
    std::string format = "ascii";
    fs::path out = "mazes";
};

struct Maze {
    int w, h;
    std::vector<unsigned char> links;
    int exitCell = -1;
    int exitDir = -1;
    int startCell = -1;

    Maze(int width, int height) : w(width), h(height), links(static_cast<std::size_t>(width * height), 0) {}
    int index(int x, int y) const { return y * w + x; }
    bool inside(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h; }
    int degree(int i) const {
        const auto v = links[static_cast<std::size_t>(i)];
        return ((v & N) != 0) + ((v & E) != 0) + ((v & S) != 0) + ((v & W) != 0);
    }
    void connect(int i, int dir) {
        const int x = i % w, y = i / w;
        const int nx = x + DX[static_cast<std::size_t>(dir)];
        const int ny = y + DY[static_cast<std::size_t>(dir)];
        if (!inside(nx, ny)) return;
        links[static_cast<std::size_t>(i)] |= static_cast<unsigned char>(BIT[static_cast<std::size_t>(dir)]);
        links[static_cast<std::size_t>(index(nx, ny))] |= static_cast<unsigned char>(OPP[static_cast<std::size_t>(dir)]);
    }
};

int randomInt(std::mt19937_64& rng, int lo, int hi) {
    return std::uniform_int_distribution<int>(lo, hi)(rng);
}

std::vector<int> shuffledDirections(std::mt19937_64& rng) {
    std::vector<int> dirs{0, 1, 2, 3};
    std::shuffle(dirs.begin(), dirs.end(), rng);
    return dirs;
}

void generateDfs(Maze& m, std::mt19937_64& rng) {
    const int total = m.w * m.h;
    std::vector<unsigned char> seen(static_cast<std::size_t>(total), 0);
    std::vector<int> stack;
    const int first = randomInt(rng, 0, total - 1);
    stack.push_back(first);
    seen[static_cast<std::size_t>(first)] = 1;

    while (!stack.empty()) {
        const int cur = stack.back();
        std::vector<int> candidates;
        const int x = cur % m.w, y = cur / m.w;
        for (int d : shuffledDirections(rng)) {
            const int nx = x + DX[static_cast<std::size_t>(d)];
            const int ny = y + DY[static_cast<std::size_t>(d)];
            if (m.inside(nx, ny)) {
                const int ni = m.index(nx, ny);
                if (!seen[static_cast<std::size_t>(ni)]) candidates.push_back(d);
            }
        }
        if (candidates.empty()) {
            stack.pop_back();
            continue;
        }
        const int d = candidates.front();
        const int ni = m.index(x + DX[static_cast<std::size_t>(d)], y + DY[static_cast<std::size_t>(d)]);
        m.connect(cur, d);
        seen[static_cast<std::size_t>(ni)] = 1;
        stack.push_back(ni);
    }
}

struct FrontierEdge { int cell; int dir; };

void generatePrim(Maze& m, std::mt19937_64& rng) {
    const int total = m.w * m.h;
    std::vector<unsigned char> seen(static_cast<std::size_t>(total), 0);
    std::vector<FrontierEdge> frontier;
    auto addFrontier = [&](int cell) {
        const int x = cell % m.w, y = cell / m.w;
        for (int d : shuffledDirections(rng)) {
            const int nx = x + DX[static_cast<std::size_t>(d)];
            const int ny = y + DY[static_cast<std::size_t>(d)];
            if (m.inside(nx, ny)) {
                const int ni = m.index(nx, ny);
                if (!seen[static_cast<std::size_t>(ni)]) frontier.push_back({cell, d});
            }
        }
    };

    const int first = randomInt(rng, 0, total - 1);
    seen[static_cast<std::size_t>(first)] = 1;
    addFrontier(first);
    while (!frontier.empty()) {
        const int pick = randomInt(rng, 0, static_cast<int>(frontier.size()) - 1);
        const FrontierEdge edge = frontier[static_cast<std::size_t>(pick)];
        frontier[static_cast<std::size_t>(pick)] = frontier.back();
        frontier.pop_back();

        const int x = edge.cell % m.w, y = edge.cell / m.w;
        const int nx = x + DX[static_cast<std::size_t>(edge.dir)];
        const int ny = y + DY[static_cast<std::size_t>(edge.dir)];
        const int ni = m.index(nx, ny);
        if (seen[static_cast<std::size_t>(ni)]) continue;
        m.connect(edge.cell, edge.dir);
        seen[static_cast<std::size_t>(ni)] = 1;
        addFrontier(ni);
    }
}

// Opens passages inside randomly placed rectangles. It only adds edges, so connectivity is preserved.
void addRooms(Maze& m, std::mt19937_64& rng, const Options& o) {
    if (o.roomDensity == 0) return;
    const int minSide = std::min(m.w, m.h);
    const int roomLo = std::min(o.roomMin, minSide);
    const int roomHi = std::max(roomLo, std::min(o.roomMax, minSide));
    const int attempts = static_cast<int>(std::max(1LL, (static_cast<long long>(m.w) * m.h * o.roomDensity) / 100 / std::max(1, roomLo * roomLo)));
    for (int n = 0; n < attempts; ++n) {
        const int rw = randomInt(rng, roomLo, roomHi);
        const int rh = randomInt(rng, roomLo, roomHi);
        const int x0 = randomInt(rng, 0, m.w - rw);
        const int y0 = randomInt(rng, 0, m.h - rh);
        for (int y = y0; y < y0 + rh; ++y) {
            for (int x = x0; x < x0 + rw; ++x) {
                const int i = m.index(x, y);
                if (x + 1 < x0 + rw) m.connect(i, 1);
                if (y + 1 < y0 + rh) m.connect(i, 2);
            }
        }
    }
}

void braid(Maze& m, std::mt19937_64& rng, int percent) {
    if (percent <= 0) return;
    std::vector<int> deadEnds;
    for (int i = 0; i < m.w * m.h; ++i) if (m.degree(i) == 1) deadEnds.push_back(i);
    std::shuffle(deadEnds.begin(), deadEnds.end(), rng);
    for (int i : deadEnds) {
        if (randomInt(rng, 1, 100) > percent || m.degree(i) != 1) continue;
        std::vector<int> closed;
        const int x = i % m.w, y = i / m.w;
        for (int d : shuffledDirections(rng)) {
            const int nx = x + DX[static_cast<std::size_t>(d)];
            const int ny = y + DY[static_cast<std::size_t>(d)];
            if (m.inside(nx, ny) && !(m.links[static_cast<std::size_t>(i)] & BIT[static_cast<std::size_t>(d)]))
                closed.push_back(d);
        }
        if (!closed.empty()) m.connect(i, closed.front());
    }
}

int directionForSide(const std::string& side, std::mt19937_64& rng) {
    if (side == "top") return 0;
    if (side == "right") return 1;
    if (side == "bottom") return 2;
    if (side == "left") return 3;
    return randomInt(rng, 0, 3);
}

void chooseExit(Maze& m, const std::string& side, std::mt19937_64& rng) {
    const int d = directionForSide(side, rng);
    int x = 0, y = 0;
    if (d == 0) { x = randomInt(rng, 0, m.w - 1); y = 0; }
    if (d == 1) { x = m.w - 1; y = randomInt(rng, 0, m.h - 1); }
    if (d == 2) { x = randomInt(rng, 0, m.w - 1); y = m.h - 1; }
    if (d == 3) { x = 0; y = randomInt(rng, 0, m.h - 1); }
    m.exitCell = m.index(x, y);
    m.exitDir = d;
}

void chooseStartFarthest(Maze& m) {
    const int total = m.w * m.h;
    std::vector<int> dist(static_cast<std::size_t>(total), -1);
    std::queue<int> q;
    q.push(m.exitCell);
    dist[static_cast<std::size_t>(m.exitCell)] = 0;
    int farthest = m.exitCell;
    while (!q.empty()) {
        const int cur = q.front(); q.pop();
        if (dist[static_cast<std::size_t>(cur)] > dist[static_cast<std::size_t>(farthest)]) farthest = cur;
        for (int d = 0; d < 4; ++d) {
            if (!(m.links[static_cast<std::size_t>(cur)] & BIT[static_cast<std::size_t>(d)])) continue;
            const int nx = cur % m.w + DX[static_cast<std::size_t>(d)];
            const int ny = cur / m.w + DY[static_cast<std::size_t>(d)];
            const int ni = m.index(nx, ny);
            if (dist[static_cast<std::size_t>(ni)] == -1) {
                dist[static_cast<std::size_t>(ni)] = dist[static_cast<std::size_t>(cur)] + 1;
                q.push(ni);
            }
        }
    }
    m.startCell = farthest;
}

std::vector<std::string> asciiMap(const Maze& m, int outW, int outH) {
    std::vector<std::string> out(static_cast<std::size_t>(outH), std::string(static_cast<std::size_t>(outW), '#'));
    for (int y = 0; y < m.h; ++y) {
        for (int x = 0; x < m.w; ++x) {
            const int i = m.index(x, y);
            out[static_cast<std::size_t>(2 * y + 1)][static_cast<std::size_t>(2 * x + 1)] = ' ';
            if (m.links[static_cast<std::size_t>(i)] & E) out[static_cast<std::size_t>(2 * y + 1)][static_cast<std::size_t>(2 * x + 2)] = ' ';
            if (m.links[static_cast<std::size_t>(i)] & S) out[static_cast<std::size_t>(2 * y + 2)][static_cast<std::size_t>(2 * x + 1)] = ' ';
        }
    }
    const int ex = m.exitCell % m.w, ey = m.exitCell / m.w;
    const int sx = m.startCell % m.w, sy = m.startCell / m.w;
    out[static_cast<std::size_t>(2 * ey + 1)][static_cast<std::size_t>(2 * ex + 1)] = 'E';
    out[static_cast<std::size_t>(2 * sy + 1)][static_cast<std::size_t>(2 * sx + 1)] = 'S';
    const int ox = 2 * ex + 1 + DX[static_cast<std::size_t>(m.exitDir)];
    const int oy = 2 * ey + 1 + DY[static_cast<std::size_t>(m.exitDir)];
    out[static_cast<std::size_t>(oy)][static_cast<std::size_t>(ox)] = ' ';
    if (outW % 2 == 0 && m.exitDir == 1)
        out[static_cast<std::size_t>(oy)][static_cast<std::size_t>(outW - 1)] = ' ';
    if (outH % 2 == 0 && m.exitDir == 2)
        out[static_cast<std::size_t>(outH - 1)][static_cast<std::size_t>(ox)] = ' ';
    return out;
}

void writeAscii(const fs::path& path, const Maze& m, int outW, int outH) {
    std::ofstream f(path);
    if (!f) throw std::runtime_error("cannot write " + path.string());
    for (const auto& row : asciiMap(m, outW, outH)) f << row << '\n';
}

void writePgm(const fs::path& path, const Maze& m, int outW, int outH) {
    std::vector<int> pixels(static_cast<std::size_t>(outW * outH), 0);
    for (int y = 0; y < m.h; ++y) for (int x = 0; x < m.w; ++x) {
        const int i = m.index(x, y);
        pixels[static_cast<std::size_t>((2 * y + 1) * outW + 2 * x + 1)] = 255;
        if (m.links[static_cast<std::size_t>(i)] & E) pixels[static_cast<std::size_t>((2 * y + 1) * outW + 2 * x + 2)] = 255;
        if (m.links[static_cast<std::size_t>(i)] & S) pixels[static_cast<std::size_t>((2 * y + 2) * outW + 2 * x + 1)] = 255;
    }
    const int ex = m.exitCell % m.w, ey = m.exitCell / m.w;
    const int sx = m.startCell % m.w, sy = m.startCell / m.w;
    pixels[static_cast<std::size_t>((2 * ey + 1) * outW + 2 * ex + 1)] = 128;
    pixels[static_cast<std::size_t>((2 * sy + 1) * outW + 2 * sx + 1)] = 200;
    const int ox = 2 * ex + 1 + DX[static_cast<std::size_t>(m.exitDir)];
    const int oy = 2 * ey + 1 + DY[static_cast<std::size_t>(m.exitDir)];
    pixels[static_cast<std::size_t>(oy * outW + ox)] = 128;
    if (outW % 2 == 0 && m.exitDir == 1)
        pixels[static_cast<std::size_t>(oy * outW + outW - 1)] = 255;
    if (outH % 2 == 0 && m.exitDir == 2)
        pixels[static_cast<std::size_t>((outH - 1) * outW + ox)] = 255;
    std::ofstream f(path);
    if (!f) throw std::runtime_error("cannot write " + path.string());
    f << "P2\n" << outW << ' ' << outH << "\n255\n";
    for (int y = 0; y < outH; ++y) {
        for (int x = 0; x < outW; ++x) f << pixels[static_cast<std::size_t>(y * outW + x)] << (x + 1 == outW ? '\n' : ' ');
    }
}

std::string jsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') { out += '\\'; out += c; }
        else if (c == '\n') out += "\\n";
        else out += c;
    }
    return out;
}

void writeMetadata(const fs::path& path, const Maze& m, const Options& o, std::uint64_t mazeSeed, int index, const std::string& mapFilename) {
    std::ofstream f(path);
    if (!f) throw std::runtime_error("cannot write " + path.string());
    const int ex = m.exitCell % m.w, ey = m.exitCell / m.w;
    const int sx = m.startCell % m.w, sy = m.startCell / m.w;
    const std::array<const char*, 4> sideNames{"top", "right", "bottom", "left"};
    int passages = 0;
    for (unsigned char v : m.links) passages += ((v & E) != 0) + ((v & S) != 0);
    f << "{\n"
      << "  \"format_version\": 2,\n"
      << "  \"generator\": \"maze-gen\",\n"
      << "  \"generator_version\": \"0.2.0\",\n"
      << "  \"map_file\": \"" << jsonEscape(mapFilename) << "\",\n"
      << "  \"algorithm\": \"" << jsonEscape(o.algorithm) << "\",\n"
      << "  \"seed\": " << mazeSeed << ",\n"
      << "  \"index\": " << index << ",\n"
      << "  \"width\": " << o.width << ",\n"
      << "  \"height\": " << o.height << ",\n"
      << "  \"cell_width\": " << m.w << ",\n"
      << "  \"cell_height\": " << m.h << ",\n"
      << "  \"braid_percent\": " << o.braid << ",\n"
      << "  \"room_density\": " << (o.algorithm == "rooms" ? o.roomDensity : 0) << ",\n"
      << "  \"passages\": " << passages << ",\n"
      << "  \"start\": {\"x\": " << (2 * sx + 1) << ", \"y\": " << (2 * sy + 1) << "},\n"
      << "  \"exit\": {\"x\": " << (2 * ex + 1) << ", \"y\": " << (2 * ey + 1) << ", \"side\": \"" << sideNames[static_cast<std::size_t>(m.exitDir)] << "\"},\n"
      << "  \"start_cell\": {\"x\": " << sx << ", \"y\": " << sy << "},\n"
      << "  \"exit_cell\": {\"x\": " << ex << ", \"y\": " << ey << "},\n"
      << "  \"map_width\": " << o.width << ",\n"
      << "  \"map_height\": " << o.height << "\n"
      << "}\n";
}

void usage() {
    std::cout <<
R"(maze-gen - deterministic maze batch generator

Usage:
  maze-gen [options]

Options:
  --algorithm dfs|prim|rooms   Generator (default: dfs)
  --width N                    Exact output map width in characters (default: 51)
  --height N                   Exact output map height in characters (default: 51)
  --count N                    Number of mazes (default: 1)
  --seed N                     Base 64-bit seed (default: 1)
  --braid 0..100               Chance to open dead-end passages (default: 0)
  --exit-side any|top|right|bottom|left (default: any)
  --room-density 0..100        Room carving intensity for rooms (default: 25)
  --room-min N                 Minimum room side in cells (default: 2)
  --room-max N                 Maximum room side in cells (default: 5)
  --format ascii|pgm|both      Output map format (default: ascii)
  --out DIR                    Output directory (default: mazes)
  --help                       Show this help

Each maze gets a map file and a JSON metadata file. Width/height are exact
exported map dimensions; JSON also records the internal cell-grid dimensions.
)";
}

int parseInt(const std::string& s, const std::string& name) {
    std::size_t used = 0;
    const int v = std::stoi(s, &used);
    if (used != s.size()) throw std::runtime_error("invalid value for " + name + ": " + s);
    return v;
}

std::uint64_t parseSeed(const std::string& s) {
    std::size_t used = 0;
    const auto v = std::stoull(s, &used);
    if (used != s.size()) throw std::runtime_error("invalid seed: " + s);
    return v;
}

Options parseArgs(int argc, char** argv) {
    Options o;
    auto value = [&](int& i, const std::string& key) -> std::string {
        if (i + 1 >= argc) throw std::runtime_error("missing value for " + key);
        return argv[++i];
    };
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--help" || a == "-h") { usage(); std::exit(0); }
        else if (a == "--algorithm") o.algorithm = value(i, a);
        else if (a == "--width") o.width = parseInt(value(i, a), a);
        else if (a == "--height") o.height = parseInt(value(i, a), a);
        else if (a == "--count") o.count = parseInt(value(i, a), a);
        else if (a == "--seed") o.seed = parseSeed(value(i, a));
        else if (a == "--braid") o.braid = parseInt(value(i, a), a);
        else if (a == "--exit-side") o.exitSide = value(i, a);
        else if (a == "--room-density") o.roomDensity = parseInt(value(i, a), a);
        else if (a == "--room-min") o.roomMin = parseInt(value(i, a), a);
        else if (a == "--room-max") o.roomMax = parseInt(value(i, a), a);
        else if (a == "--format") o.format = value(i, a);
        else if (a == "--out") o.out = value(i, a);
        else throw std::runtime_error("unknown option: " + a);
    }
    if (o.width < 5 || o.height < 5 || o.count < 1) throw std::runtime_error("width/height must be >= 5 and count >= 1");
    const long long cellWidth = (o.width - 1) / 2;
    const long long cellHeight = (o.height - 1) / 2;
    if (o.width > 20001 || o.height > 20001 || cellWidth * cellHeight > 25000000LL)
        throw std::runtime_error("maze dimensions are too large (maximum 25 million internal cells)");
    if (o.algorithm != "dfs" && o.algorithm != "prim" && o.algorithm != "rooms")
        throw std::runtime_error("algorithm must be dfs, prim or rooms");
    if (o.braid < 0 || o.braid > 100 || o.roomDensity < 0 || o.roomDensity > 100)
        throw std::runtime_error("braid and room-density must be in range 0..100");
    if (o.roomMin < 2 || o.roomMax < o.roomMin) throw std::runtime_error("room sizes must satisfy 2 <= room-min <= room-max");
    if (o.exitSide != "any" && o.exitSide != "top" && o.exitSide != "right" && o.exitSide != "bottom" && o.exitSide != "left")
        throw std::runtime_error("invalid exit-side");
    if (o.format != "ascii" && o.format != "pgm" && o.format != "both")
        throw std::runtime_error("format must be ascii, pgm or both");
    return o;
}

void generateOne(const Options& o, int index) {
    const std::uint64_t mazeSeed = o.seed + static_cast<std::uint64_t>(index) * 0x9E3779B97F4A7C15ULL;
    std::mt19937_64 rng(mazeSeed);
    Maze m((o.width - 1) / 2, (o.height - 1) / 2);
    if (o.algorithm == "prim") generatePrim(m, rng);
    else generateDfs(m, rng);
    if (o.algorithm == "rooms") addRooms(m, rng, o);
    braid(m, rng, o.braid);
    chooseExit(m, o.exitSide, rng);
    chooseStartFarthest(m);

    fs::create_directories(o.out);
    std::ostringstream stem;
    stem << "maze_" << std::setw(6) << std::setfill('0') << (index + 1);
    const bool hasAscii = (o.format == "ascii" || o.format == "both");
    if (hasAscii) writeAscii(o.out / (stem.str() + ".txt"), m, o.width, o.height);
    if (o.format == "pgm" || o.format == "both") writePgm(o.out / (stem.str() + ".pgm"), m, o.width, o.height);
    writeMetadata(o.out / (stem.str() + ".json"), m, o, mazeSeed, index + 1,
                  hasAscii ? stem.str() + ".txt" : "");
}

} // namespace

int main(int argc, char** argv) {
    try {
        const Options o = parseArgs(argc, argv);
        for (int i = 0; i < o.count; ++i) {
            generateOne(o, i);
            std::cout << "Generated " << (i + 1) << "/" << o.count << '\n';
        }
        std::cout << "Output: " << fs::absolute(o.out).string() << '\n';
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << '\n';
        return 1;
    }
}
