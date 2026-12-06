// ctxpack — Ultra-fast, zero-dependency C++17 codebase context & token compressor for AI agents.
// Reduces LLM prompt tokens by 60-90% by extracting structural repo maps (signatures, classes,
// imports, docstrings) or compacting code cleanly in milliseconds.
//
// Build: g++ -O3 -std=c++17 ctxpack.cpp -o ctxpack
// Usage: ./ctxpack [dir] [--mode map|compact|full] [--max-tokens N] [--ext py,cpp,ts]

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static const std::set<std::string> SKIP_DIRS = {
    ".git", "node_modules", "__pycache__", ".venv", "venv", "dist", "build",
    "target", ".next", ".nuxt", ".cache", ".pytest_cache", ".mypy_cache",
    "coverage", ".idea", ".vscode", "vendor", "out"
};

static const std::set<std::string> CODE_EXTS = {
    ".py", ".cpp", ".cc", ".cxx", ".c", ".h", ".hpp", ".rs", ".go",
    ".js", ".jsx", ".ts", ".tsx", ".java", ".kt", ".swift", ".rb",
    ".sh", ".bash", ".sql", ".toml", ".yaml", ".yml", ".json", ".md", ".tex"
};

static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static size_t indent_of(const std::string& s) {
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
    return i;
}

static bool starts_with(const std::string& s, const std::string& p) {
    return s.size() >= p.size() && s.compare(0, p.size(), p) == 0;
}

static bool is_binary_buffer(const std::string& buf) {
    size_t check = std::min<size_t>(buf.size(), 4096);
    for (size_t i = 0; i < check; ++i) {
        if (buf[i] == '\0') return true;
    }
    return false;
}

// Fast heuristic token estimator (~4 chars/token for code)
static size_t estimate_tokens_bytes(size_t bytes) {
    return (bytes + 3) / 4;
}

static size_t estimate_tokens(const std::string& s) {
    return estimate_tokens_bytes(s.size());
}

// Extract structural map (signatures, classes, structs, imports, headings)
static std::string extract_map(const std::string& content, const std::string& ext) {
    std::istringstream iss(content);
    std::ostringstream out;
    std::string line;
    int line_no = 0;
    int kept = 0;

    while (std::getline(iss, line)) {
        line_no++;
        std::string t = trim(line);
        if (t.empty()) continue;

        bool keep = false;
        if (ext == ".py") {
            if (starts_with(t, "def ") || starts_with(t, "async def ") ||
                starts_with(t, "class ") || starts_with(t, "@") ||
                (indent_of(line) == 0 && (starts_with(t, "import ") || starts_with(t, "from ")))) {
                keep = true;
            }
        } else if (ext == ".cpp" || ext == ".cc" || ext == ".cxx" || ext == ".c" || ext == ".h" || ext == ".hpp") {
            if (starts_with(t, "#include ") || starts_with(t, "struct ") || starts_with(t, "class ") ||
                starts_with(t, "enum ") || starts_with(t, "namespace ") || starts_with(t, "template")) {
                keep = true;
            } else if (indent_of(line) <= 4 && t.find('(') != std::string::npos &&
                       t.find(';') == std::string::npos && !starts_with(t, "if") &&
                       !starts_with(t, "for") && !starts_with(t, "while") && !starts_with(t, "switch") &&
                       !starts_with(t, "//") && !starts_with(t, "*") && !starts_with(t, "return")) {
                keep = true;
            }
        } else if (ext == ".ts" || ext == ".tsx" || ext == ".js" || ext == ".jsx") {
            if (starts_with(t, "export ") || starts_with(t, "function ") || starts_with(t, "async function ") ||
                starts_with(t, "class ") || starts_with(t, "interface ") || starts_with(t, "type ") ||
                starts_with(t, "import ")) {
                keep = true;
            }
        } else if (ext == ".rs") {
            if (starts_with(t, "pub ") || starts_with(t, "fn ") || starts_with(t, "async fn ") ||
                starts_with(t, "struct ") || starts_with(t, "enum ") || starts_with(t, "trait ") ||
                starts_with(t, "impl ") || starts_with(t, "mod ")) {
                keep = true;
            }
        } else if (ext == ".go") {
            if (starts_with(t, "package ") || starts_with(t, "func ") || starts_with(t, "type ")) {
                keep = true;
            }
        } else if (ext == ".md" || ext == ".tex") {
            if (starts_with(t, "#") || starts_with(t, "\\section") || starts_with(t, "\\subsection") ||
                starts_with(t, "\\title") || starts_with(t, "\\begin{theorem}")) {
                keep = true;
            }
        } else {
            if (line_no <= 12) keep = true;
        }

        if (keep) {
            std::string ind(std::min<size_t>(indent_of(line), 8), ' ');
            out << "L" << line_no << ": " << ind << t << "\n";
            kept++;
        }
    }
    if (kept == 0) {
        out << "(no top-level symbols extracted; " << line_no << " lines)\n";
    }
    return out.str();
}

// Compact mode: strips pure comment lines & extra blank lines, normalizes indentation (preserves logic!)
static std::string compact_code(const std::string& content, const std::string& ext) {
    std::istringstream iss(content);
    std::ostringstream out;
    std::string line;
    bool prev_blank = true;

    while (std::getline(iss, line)) {
        std::string t = trim(line);
        if (t.empty()) {
            if (!prev_blank) { out << "\n"; prev_blank = true; }
            continue;
        }
        if (ext == ".py" && starts_with(t, "#")) continue;
        if ((ext == ".cpp" || ext == ".c" || ext == ".h" || ext == ".hpp" ||
             ext == ".ts" || ext == ".js" || ext == ".rs" || ext == ".go" || ext == ".java") &&
            starts_with(t, "//")) continue;

        size_t ind = indent_of(line);
        // Preserve exact indentation for indentation-sensitive formats (Python, YAML)
        if (ext == ".py" || ext == ".yaml" || ext == ".yml") {
            out << line.substr(0, ind) << t << "\n";
        } else {
            out << std::string(ind / 2, ' ') << t << "\n";
        }
        prev_blank = false;
    }
    return out.str();
}

int main(int argc, char** argv) {
    std::string root_str = ".";
    std::string mode = "map";
    std::string out_file = "";
    size_t max_tokens = 0;
    bool stats_only = false;
    std::set<std::string> allowed_exts;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--mode" && i + 1 < argc) mode = argv[++i];
        else if (a == "--out" && i + 1 < argc) out_file = argv[++i];
        else if (a == "--max-tokens" && i + 1 < argc) max_tokens = std::stoull(argv[++i]);
        else if (a == "--ext" && i + 1 < argc) {
            std::istringstream es(argv[++i]);
            std::string item;
            while (std::getline(es, item, ',')) {
                item = trim(item);
                if (item.empty()) continue;
                if (item[0] != '.') item = "." + item;
                allowed_exts.insert(item);
            }
        }
        else if (a == "--stats") stats_only = true;
        else if (a == "-h" || a == "--help") {
            std::cout << "ctxpack — Ultra-fast zero-dependency codebase context packer for AI agents\n"
                      << "Usage: ctxpack [dir] [--mode map|compact|full] [--max-tokens N] [--ext py,cpp,ts] [--out file] [--stats]\n";
            return 0;
        } else if (!starts_with(a, "-")) {
            root_str = a;
        }
    }
    const auto& active_exts = allowed_exts.empty() ? CODE_EXTS : allowed_exts;

    auto t0 = std::chrono::steady_clock::now();
    fs::path root = fs::weakly_canonical(root_str);
    std::vector<fs::path> files;

    for (auto it = fs::recursive_directory_iterator(root, fs::directory_options::skip_permission_denied);
         it != fs::recursive_directory_iterator(); ++it) {
        const auto& p = it->path();
        if (it->is_directory()) {
            if (SKIP_DIRS.count(p.filename().string())) it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file()) continue;
        std::string ext = p.extension().string();
        if (!active_exts.count(ext)) continue;
        if (fs::file_size(p) > 2 * 1024 * 1024) continue; // skip >2MB data files
        files.push_back(p);
    }
    std::sort(files.begin(), files.end());

    size_t raw_tokens = 0;
    std::ostringstream packed;
    std::string header = "# REPO CONTEXT PACK (" + root.filename().string() + " | mode=" + mode + ")\n\n";
    packed << header;
    size_t packed_bytes = header.size();

    size_t files_included = 0;
    for (const auto& p : files) {
        std::ifstream in(p, std::ios::binary);
        if (!in) continue;
        std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (is_binary_buffer(content)) continue;

        raw_tokens += estimate_tokens(content);

        std::string rel = fs::relative(p, root).generic_string();
        std::string ext = p.extension().string();
        std::string body = (mode == "map") ? extract_map(content, ext)
                         : (mode == "compact" ? compact_code(content, ext) : content);

        std::string block = "## " + rel + "\n" + body + "\n";
        if (max_tokens > 0 && estimate_tokens_bytes(packed_bytes + block.size()) > max_tokens) {
            packed << "... [truncated at --max-tokens=" << max_tokens << "]\n";
            break;
        }
        packed << block;
        packed_bytes += block.size();
        files_included++;
    }

    std::string final_out = packed.str();
    size_t out_tokens = estimate_tokens(final_out);
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    double saved_pct = raw_tokens > 0 ? 100.0 * (1.0 - static_cast<double>(out_tokens) / raw_tokens) : 0.0;

    if (!out_file.empty()) {
        std::ofstream fout(out_file);
        fout << final_out;
    } else if (!stats_only) {
        std::cout << final_out;
    }

    std::cerr << "[ctxpack] " << files_included << " files | mode=" << mode
              << " | raw=~" << raw_tokens << " tok -> packed=~" << out_tokens << " tok ("
              << std::fixed << std::setprecision(1) << saved_pct << "% saved) in "
              << std::setprecision(2) << ms << " ms\n";
    return 0;
}
