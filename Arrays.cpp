// input_generator.cpp — MSVC-friendly
#define _CRT_SECURE_NO_WARNINGS
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

using i32 = int32_t;
using u64 = uint64_t;

// يكتب المخزن المؤقت إلى الملف ثم يفرغه
static void flush_buf(std::FILE* fp, std::string& buf) {
    if (!buf.empty()) {
        std::fwrite(buf.data(), 1, buf.size(), fp);
        buf.clear();
    }
}

// توليد ملف لمصفوفة حجمها N بقيم ضمن [1, N]
static void generate_file(u64 N, const std::string& filename, std::mt19937_64& rng) {
    if (N >= 1000000000ull) {
        std::cerr << "[Note] Generating 1e9 numbers as TEXT may exceed 10–12 GB and take a long time.\n";
    }

    std::FILE* fp = std::fopen(filename.c_str(), "wb");
    if (!fp) {
        std::cerr << "Cannot open file: " << filename << "\n";
        return;
    }

    std::uniform_int_distribution<i32> dist(1, (i32)N);

    std::string buf;
    buf.reserve(8 * 1024 * 1024); // 8MB buffer

    const u64 report_every = std::max<u64>(N / 10, 1);
    auto t0 = std::chrono::steady_clock::now();

    for (u64 i = 0; i < N; ++i) {
        i32 x = dist(rng);
        char tmp[16];
        int len = std::snprintf(tmp, sizeof(tmp), "%d\n", x);
        buf.append(tmp, tmp + len);

        if (buf.size() >= 8 * 1024 * 1024) flush_buf(fp, buf);
        if ((i + 1) % report_every == 0) {
            double pct = (100.0 * (i + 1)) / double(N);
            std::cerr << "  " << std::fixed << std::setprecision(1) << pct << "%\r";
        }
    }
    flush_buf(fp, buf);
    std::fclose(fp);

    auto t1 = std::chrono::steady_clock::now();
    double sec = std::chrono::duration<double>(t1 - t0).count();
    std::cerr << "Generated " << filename << " with N=" << N << " in " << sec << " s.\n";
}

int main(int argc, char** argv) {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    // الأحجام المطلوبة افتراضيًا
    std::vector<u64> Ns = { 1000ull, 100000ull, 10000000ull, 100000000ull };

    // خيارات سطر الأوامر:
    // --include-1e9  لإضافة 1e9
    // --n=VALUE      لتوليد حجم واحد فقط
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--include-1e9") {
            Ns.push_back(1000000000ull);
        }
        else if (arg.rfind("--n=", 0) == 0) {
            u64 N = std::strtoull(arg.c_str() + 4, nullptr, 10);
            if (N > 0) Ns = { N };
        }
    }

    std::mt19937_64 rng(123456789); // seed ثابت

    for (u64 N : Ns) {
        std::string name = std::string("array_n_") + std::to_string(N) + ".txt";
        std::cerr << "Generating file: " << name << " (N=" << N << ")...\n";
        generate_file(N, name, rng);
    }

    std::cerr << "All input files are ready.\n";
    return 0;
}
