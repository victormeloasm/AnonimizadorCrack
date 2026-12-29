#include <algorithm>
#include <array>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

constexpr unsigned N = 1024;

std::vector<std::string> split(const std::string& line) {
    std::vector<std::string> fields;
    std::size_t pos = 0;
    while (true) {
        auto end = line.find('\t', pos);
        fields.push_back(line.substr(pos, end - pos));
        if (end == std::string::npos) return fields;
        pos = end + 1;
    }
}

std::string cpf(unsigned base) {
    auto s = std::to_string(base);
    for (int w : {10, 11}) {
        int sum = 0;
        for (char c : s) sum += (c - '0') * w--;
        int r = sum % 11;
        s += char('0' + (r < 2 ? 0 : 11-r));
    }
    return s;
}

bool valid(const std::string& s) {
    if (s.size() != 11 || !std::all_of(s.begin(), s.end(), [](char c){return c >= '0' && c <= '9';}))
        return false;
    if (std::all_of(s.begin(), s.end(), [&](char c){return c == s[0];})) return false;
    int sum = 0;
    for (int i = 0; i < 9; ++i) sum += (s[i] - '0') * (10-i);
    if (s[9] - '0' != (sum % 11 < 2 ? 0 : 11 - sum%11)) return false;
    sum = 0;
    for (int i = 0; i < 10; ++i) sum += (s[i] - '0') * (11-i);
    return s[10] - '0' == (sum % 11 < 2 ? 0 : 11 - sum%11);
}

int main() try {
    constexpr std::array<const char*, 7> columns{
        "cpf","IdCpf","cpf_id","email","id_email","observacao","IdCliente"
    };
    std::map<std::string,std::string> expected;
    for (auto mode : {"Pass","Block"})
        for (auto column : columns)
            expected.emplace(std::string(mode) + "/" + column, "");
    std::array<bool, N> seen{};
    std::set<std::string> outputs;
    std::array<unsigned, 10> hist{};
    std::array<unsigned, 9> changed{};
    unsigned rows=0, malformed=0, collisions=0, repeat=0, normalization=0;
    unsigned fixed=0, equalKeys=0, totalDiff=0, policyFails=0, policyTests=0;
    std::string line;
    bool header=false;
    while (std::getline(std::cin,line)) {
        if (!line.empty() && line.back()=='\r') line.pop_back();
        if (line.empty()) continue;
        auto f=split(line);
        if (!header) {
            if (line!="ANONIMIZADOR-SYNTHETIC-AUDIT-v1")
                throw std::runtime_error("invalid fixture header");
            header=true;
            continue;
        }
        if (f[0]=="pair" && f.size()==7) {
            std::size_t consumed{};
            auto i=std::stoul(f[1], &consumed);
            if (consumed != f[1].size() || i >= N || seen[i])
                throw std::runtime_error("invalid/duplicate fixture index");
            seen[i]=true;
            ++rows;
            const auto& a=f[2]; const auto& b=f[3]; const auto& again=f[4];
            const auto& normalized=f[5]; const auto& alternate=f[6];
            bool ok=true;
            for (unsigned j=2; j<7; ++j)
                if (!valid(f[j])) { ++malformed; ok=false; }
            if (!ok) continue;
            if (!outputs.insert(a).second) ++collisions;
            if (!outputs.insert(b).second) ++collisions;
            if (a!=again) ++repeat;
            if (a!=normalized) ++normalization;
            fixed+= (a==cpf(123400000u+2u*static_cast<unsigned>(i)));
            fixed+= (b==cpf(123400001u+2u*static_cast<unsigned>(i)));
            equalKeys+= (a==alternate);
            unsigned d=0;
            for (unsigned j=0; j<9; ++j) {
                if (a[j]!=b[j]) {++d; ++changed[j];}
            }
            hist[d]++;
            totalDiff+=d;
        } else if (f[0]=="policy" && f.size()==4) {
            auto id=f[1]+"/"+f[2];
            auto it=expected.find(id);
            if (it==expected.end() || !it->second.empty() ||
                (f[3]!="unchanged" && f[3]!="transformed" && f[3]!="blocked"))
                throw std::runtime_error("invalid/duplicate policy result");
            it->second=f[3];
            ++policyTests;
        } else {
            throw std::runtime_error("unexpected fixture record");
        }
    }
    if (!header || rows!=N || policyTests!=expected.size())
        throw std::runtime_error("incomplete fixture");

    std::cout << "ANONIMIZADOR | Synthetic differential audit\n\n"
                 "[1] Policy / sample protection\n";
    for (const auto& [id,state] : expected) {
        // IdCliente is intentionally a non-sensitive internal test identifier.
        const bool isId=id.ends_with("/IdCliente");
        const bool unknown=id.ends_with("/observacao");
        bool ok;
        if (isId) ok=state=="unchanged";
        else if (unknown) ok=id.starts_with("Block/") ? state=="blocked" : true;
        else if (id.ends_with("/cpf") || id.ends_with("/email")) ok=state=="transformed";
        else ok=state!="unchanged"; // either mask or withhold sensitive fixtures
        if (!ok) ++policyFails;
        std::cout << std::left << std::setw(24) << id << std::setw(14) << state
                  << (ok ? "OK" : "FAIL") << '\n';
    }
    std::cout << "\n[2] Transformation invariants\n"
              << "Pairs: " << rows << "\nInvalid CPF outputs: " << malformed
              << "\nCollisions among distinct test inputs: " << collisions
              << "\nRepeat mismatches: " << repeat
              << "\nMask-normalization mismatches: " << normalization
              << "\nObserved fixed points: " << fixed
              << "\nObserved equal outputs under two public test keys: " << equalKeys
              << "\n\n[3] Differential distribution (9 data digits, excludes check digits)\n";
    unsigned usable=0;
    for (unsigned count : hist) usable+=count;
    if (usable) {
        std::cout << std::fixed << std::setprecision(3)
                  << "Mean changed digits: " << double(totalDiff)/usable
                  << " / 9 (random-digit heuristic: 8.1)\n";
        for (unsigned i=0; i<hist.size(); ++i)
            std::cout << i << " : " << hist[i] << '\n';
        std::cout << "Per-position change rate:";
        for (auto count : changed) std::cout << ' ' << double(count)/usable;
        std::cout << '\n';
    }
    std::cout << "\nDiffusion and fixed-point measurements are descriptive, not a key-recovery test.\n";
    const auto failures=policyFails+malformed+collisions+repeat+normalization;
    std::cout << "Invariant/policy failures: " << failures << '\n';
    return failures ? 1 : 0;
} catch (const std::exception& ex) {
    std::cerr << "Audit input error: " << ex.what() << '\n';
    return 2;
}
