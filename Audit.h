#pragma once
#include "Partitions.h"
#include <filesystem>
#include <format>
#include <map>
#include <set>
#include <algorithm>
namespace audit {
using namespace slots;
namespace fs = std::filesystem;
struct Row {
    U armor, addon, item, model, afterItem, afterModel;
    std::string name, plugin, source, file;
};
inline std::string normalize(std::string s) {
    for (auto &c : s) {
        if (c == '/')
            c = '\\';
        else if (c >= 'A' && c <= 'Z')
            c += 32;
    }
    if (s.starts_with("meshes\\"))
        s.erase(0, 7);
    return s;
}
inline bool emptyFemaleOverlay(bool female, bool verifiedSource, const char* model) {
    return female && verifiedSource && model &&
        normalize(model)==R"(actors\character\character assets\tng\f_blank.nif)";
}
inline bool safeFile(const std::string &s) {
    return s.ends_with(".nif") && s.front() != '\\' && s.find("..") == s.npos &&
           s.find_first_of(":*?\"<>|\r\n\t") == s.npos;
}
inline std::string numbers(U m) {
    std::string s;
    for (unsigned i = 0; i < 32; ++i)
        if (m & (1u << i)) {
            if (!s.empty())
                s += " ";
            s += std::to_string(i + 30);
        }
    return s.empty() ? "-" : s;
}
struct Mesh {
    U bits{};
    std::string status = "未調査";
    U partial{};
    std::string detail;
};
inline Mesh probe(const std::string &path) {
    Report r;
    U bits = slots::read(path, &r);
    if (r.reason == "missing") {
        auto e = GetFileAttributesA(path.c_str());
        auto code = GetLastError();
        r.reason =
            e == INVALID_FILE_ATTRIBUTES && (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND)
                ? "未検出"
                : "読取不可";
    }
    if (r.helpers)
        r.reason += " SMP";
    return {bits, r.reason, r.partial, r.detail};
}
struct Pair {
    Mesh low, high;
    bool paired = false;
    U reliable() const { return !paired ? high.bits : low.bits == high.bits ? high.bits : 0; }
};
struct Variants {
    std::set<std::pair<U, U>> masks;
};
inline std::vector<std::string> flags(const Row &r, const Pair &p, bool diff) {
    std::vector<std::string> issues;
    if (r.file.empty())
        issues.push_back("女性用パスなし");
    else if (!safeFile(r.file))
        issues.push_back("パス確認");
    else if (!p.reliable()) {
        if (p.high.status == "未検出" || p.low.status == "未検出")
            issues.push_back("NIF未検出");
        else if (p.high.bits && p.low.bits)
            issues.push_back("体重差分不一致");
        else
            issues.push_back("NIF判定保留");
    }
    if (r.armor && r.item != r.model)
        issues.push_back("ARMO・ARMA差異");
    if (diff)
        issues.push_back("同一NIF設定差");
    if (auto nif = p.reliable()) {
        if (nif != r.model)
            issues.push_back("ARMA・NIF差異");
        if (r.armor && nif != r.item)
            issues.push_back("ARMO・NIF差異");
        if ((r.model & leg) && !(nif & leg))
            issues.push_back("ARMAの53未使用候補");
        if ((r.model & leg) && !(r.model & body) && (nif & leg) && !(nif & body))
            issues.push_back("素体53競合候補");
    }
    return issues;
}
inline std::string cell(std::string s) {
    std::string out = "\"";
    auto n = s.find_first_not_of(" \t\r\n");
    if (n != s.npos && std::string_view("=+-@").find(s[n]) != s.npos && s != "-")
        out += "'";
    for (char c : s) {
        if (c == '"')
            out += c;
        out += (c == '\r' || c == '\n' || c == '\t') ? ' ' : c;
    }
    return out + "\"";
}
inline void publish(const fs::path &tmp, const fs::path &final) {
    if (!MoveFileExW(tmp.c_str(), final.c_str(), MOVEFILE_REPLACE_EXISTING))
        throw std::runtime_error("cannot publish report");
}
inline void write(const fs::path &dir, const std::vector<Row> &rows,
                  const std::string &root = "Data\\meshes\\") {
    std::map<std::string, Variants> variants;
    std::map<std::string, Mesh> cache;
    std::map<std::string, size_t> totals;
    std::set<U> armors, addons;
    for (auto &r : rows) {
        if (r.armor)
            armors.insert(r.armor);
        addons.insert(r.addon);
        if (r.armor && safeFile(r.file))
            variants[r.file].masks.emplace(r.item, r.model);
    }
    auto get = [&](const std::string &f) {
        auto [i, fresh] = cache.try_emplace(f);
        if (fresh)
            i->second = probe(root + f);
        return i->second;
    };
    auto csv = dir / "UBE53Audit.csv", txt = dir / "UBE53Audit.txt";
    auto tmp = dir / "UBE53Audit.csv.tmp", note = dir / "UBE53Audit.txt.tmp";
    std::ofstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.open(tmp, std::ios::binary);
    out << "\xEF\xBB\xBF"
           "所見（補正前）,既存補正,装備名,ARMO元,ARMO ID,ARMA元,ARMA "
           "ID,ARMO前,ARMA前,ARMO後,ARMA後,NIF相対パス,指定NIF状態,指定NIF枠,相方状態,相方枠,"
           "設定パターン数,指定NIF参考枠,相方参考枠,指定NIF補助形状,相方補助形状\r\n";
    size_t changed = 0;
    for (auto &r : rows) {
        Pair p;
        size_t n = 0;
        if (safeFile(r.file)) {
            n = variants[r.file].masks.size();
            p.high = get(r.file);
            if (r.file.ends_with("_1.nif") || r.file.ends_with("_0.nif")) {
                auto other = r.file;
                auto &digit = other[other.size() - 5];
                digit = digit == '1' ? '0' : '1';
                p.paired = true;
                p.low = get(other);
            }
        }
        auto issues = flags(r, p, n > 1);
        std::string list;
        for (auto &s : issues) {
            ++totals[s];
            if (!list.empty())
                list += " / ";
            list += s;
        }
        bool edit = r.item != r.afterItem || r.model != r.afterModel;
        changed += edit;
        out << cell(list.empty() ? "該当なし" : list) << "," << (edit ? "あり" : "なし") << ","
            << cell(r.name) << "," << cell(r.plugin) << "," << std::format("0x{:08X}", r.armor) << ","
            << cell(r.source) << "," << std::format("0x{:08X}", r.addon) << "," << numbers(r.item) << ","
            << numbers(r.model) << "," << numbers(r.afterItem) << "," << numbers(r.afterModel) << ","
            << cell(r.file) << "," << p.high.status << "," << numbers(p.high.bits) << ","
            << (p.paired ? p.low.status : "対象外") << "," << numbers(p.low.bits) << "," << n << ","
            << numbers(p.high.partial) << "," << numbers(p.low.partial) << "," << cell(p.high.detail) << ","
            << cell(p.low.detail) << "\r\n";
    }
    out.close();
    out.open(note, std::ios::binary);
    out << "\xEF\xBB\xBF"
           "UBE53Fix 1.0.0　女性用・三人称モデル診断\r\n装備 "
        << armors.size() << " 件　ARMA " << addons.size() << " 件　組み合わせ " << rows.size()
        << " 行　調査NIF " << cache.size() << " 件\r\n既存補正で変更された行 " << changed
        << "\r\n\r\n補正前の所見（行数、重複あり）\r\n";
    for (auto &[s, n] : totals)
        out << s << "　" << n << "\r\n";
    out << "\r\n差異は要確認の候補です。複数ARMAや意図的な非表示も含みます。\r\n未検出はDataから直接読めない"
           "パスです。BSA収録や片方の体重ファイルが不要な装備もあります。\r\n詳細は UBE53Audit.csv "
           "を参照してください。\r\n";
    out.close();
    publish(tmp, csv);
    publish(note, txt);
}
} // namespace audit
