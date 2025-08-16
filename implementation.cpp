// sorter_runner.cpp — Visual Studio (MSVC) compatible
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using i32 = int32_t;
using u64 = uint64_t;

struct Counters { u64 comps = 0, moves = 0; };
struct Timer {
    std::chrono::steady_clock::time_point t0;
    void start() { t0 = std::chrono::steady_clock::now(); }
    double stop() const {
        auto t1 = std::chrono::steady_clock::now();
        return std::chrono::duration<double>(t1 - t0).count();
    }
};

// ==================== Fast text loader ====================
static bool load_txt_ints(const std::string& file, std::vector<i32>& out) {
    std::FILE* fp = nullptr;
    if (fopen_s(&fp, file.c_str(), "rb") != 0 || !fp) {
        std::cerr << "Cannot open: " << file << "\n"; return false;
    }
    const size_t B = 1u << 20; // 1 MB
    std::vector<char> buf(B);
    out.clear(); out.reserve(1024);

    long long cur = 0; bool in_num = false, neg = false;
    auto flush_num = [&]() {
        if (in_num) { if (neg) cur = -cur; out.push_back((i32)cur); cur = 0; in_num = false; neg = false; }
        };

    while (true) {
        size_t n = std::fread(buf.data(), 1, B, fp);
        if (!n) break;
        for (size_t i = 0; i < n; ++i) {
            char c = buf[i];
            if (c == '-') { neg = true; in_num = true; }
            else if (c >= '0' && c <= '9') { cur = cur * 10 + (c - '0'); in_num = true; }
            else { flush_num(); }
        }
    }
    flush_num();
    std::fclose(fp);
    return true;
}

// ==================== Sorts with counters ====================
inline bool less_cmp(const i32& a, const i32& b, Counters& c) { c.comps++; return a < b; }
inline void do_swap(i32& a, i32& b, Counters& c) { if (&a != &b) { i32 t = a; a = b; b = t; c.moves += 3; } }

// Heapsort
static void siftDown(i32* a, int n, int i, Counters& cnt) {
    while (true) {
        int l = (i << 1) + 1, r = l + 1, m = i;
        if (l < n && less_cmp(a[m], a[l], cnt)) m = l;
        if (r < n&& less_cmp(a[m], a[r], cnt)) m = r;
        if (m == i) break;
        do_swap(a[i], a[m], cnt); i = m;
    }
}
static void heapsort(i32* a, int n, Counters& cnt) {
    for (int i = (n >> 1) - 1; i >= 0; --i) siftDown(a, n, i, cnt);
    for (int end = n - 1; end > 0; --end) { do_swap(a[0], a[end], cnt); siftDown(a, end, 0, cnt); }
}

// Quicksort (introsort: median-of-three + Hoare + fallback)
static int median3(i32* a, int l, int m, int r, Counters& c) {
    if (less_cmp(a[m], a[l], c)) do_swap(a[l], a[m], c);
    if (less_cmp(a[r], a[l], c)) do_swap(a[l], a[r], c);
    if (less_cmp(a[r], a[m], c)) do_swap(a[m], a[r], c);
    return m;
}
static int hoare(i32* a, int l, int r, Counters& c) {
    int m = l + ((r - l) >> 1);
    int pm = median3(a, l, m, r, c);
    i32 pivot = a[pm]; c.moves++;
    int i = l - 1, j = r + 1;
    while (true) {
        do { ++i; } while (less_cmp(a[i], pivot, c));
        do { --j; } while (less_cmp(pivot, a[j], c));
        if (i >= j) return j;
        do_swap(a[i], a[j], c);
    }
}
static void insertion(i32* a, int l, int r, Counters& c) {
    for (int i = l + 1; i <= r; ++i) {
        i32 key = a[i]; c.moves++; int j = i - 1;
        while (j >= l && less_cmp(key, a[j], c)) { a[j + 1] = a[j]; c.moves++; --j; }
        a[j + 1] = key; c.moves++;
    }
}
static void introsort_impl(i32* a, int l, int r, int depth, Counters& c) {
    const int CUT = 24;
    while (l < r) {
        if (r - l + 1 <= CUT) { insertion(a, l, r, c); return; }
        if (depth == 0) { heapsort(a + l, r - l + 1, c); return; }
        int p = hoare(a, l, r, c); --depth;
        if (p - l < r - (p + 1)) { introsort_impl(a, l, p, depth, c); l = p + 1; }
        else { introsort_impl(a, p + 1, r, depth, c); r = p; }
    }
}
static void quicksort(i32* a, int n, Counters& c) {
    int d = 0; for (int m = n; m > 1; m >>= 1) ++d; d *= 2;
    introsort_impl(a, 0, n - 1, d, c);
}

// Mergesort (bottom-up بذاكرة واحدة)
static void merge_runs(i32* src, i32* dst, int L, int M, int R, Counters& c) {
    int i = L, j = M, k = L;
    while (i < M && j < R) {
        if (!less_cmp(src[j], src[i], c)) { dst[k++] = src[i++]; c.moves++; }
        else { dst[k++] = src[j++]; c.moves++; }
    }
    while (i < M) { dst[k++] = src[i++]; c.moves++; }
    while (j < R) { dst[k++] = src[j++]; c.moves++; }
}
static void mergesort_bottomup(i32* a, int n, Counters& c) {
    std::vector<i32> buf(n);
    i32* src = a; i32* dst = buf.data();
    for (int w = 1; w < n; w <<= 1) {
        for (int i = 0; i < n; i += (w << 1)) {
            int L = i, M = std::min(i + w, n), R = std::min(i + (w << 1), n);
            merge_runs(src, dst, L, M, R, c);
        }
        std::swap(src, dst);
    }
    if (src != a) { std::memcpy(a, src, size_t(n) * sizeof(i32)); c.moves += n; }
}

// ==================== Harness ====================
struct Result { std::string alg; u64 n; double sec; u64 comps; u64 moves; };

static Result run_alg(const std::string& name, void(*fn)(i32*, int, Counters&), const std::vector<i32>& base) {
    std::vector<i32> a = base; // نفس البيانات لكل خوارزمية
    Counters cnt; Timer T; T.start();
    fn(a.data(), (int)a.size(), cnt);
    double s = T.stop();
    return { name,(u64)a.size(),s,cnt.comps,cnt.moves };
}

static void print_header() {
    std::cout << "\nalgorithm         n            seconds     comparisons           moves\n";
    std::cout << "--------------------------------------------------------------------------\n";
}
static void print_row(const Result& r) {
    std::cout.setf(std::ios::left);  std::cout.width(15); std::cout << r.alg;
    std::cout.setf(std::ios::right); std::cout.width(15); std::cout << r.n;
    std::cout.width(15); std::cout << std::fixed << std::setprecision(6) << r.sec;
    std::cout.width(18); std::cout << r.comps;
    std::cout.width(15); std::cout << r.moves << "\n";
}
static void write_csv_row(std::FILE* f, const Result& r) {
    std::fprintf(f, "%s,%llu,%.6f,%llu,%llu\n", r.alg.c_str(),
        (unsigned long long)r.n, r.sec,
        (unsigned long long)r.comps, (unsigned long long)r.moves);
}

int main() {
    // الأحجام المطلوبة – 1e9 اختياري (سيُجرَّب إن وجد ملفه)
    std::vector<u64> Ns = { 1000ull, 100000ull, 10000000ull, 100000000ull, 1000000000ull };

    std::FILE* csv = nullptr; fopen_s(&csv, "results.csv", "w");
    if (!csv) { std::cerr << "Cannot open results.csv\n"; return 1; }
    std::fprintf(csv, "algorithm,n,seconds,comparisons,moves\n");

    print_header();

    for (u64 N : Ns) {
        std::string file = std::string("array_n_") + std::to_string(N) + ".txt";
        std::vector<i32> base;
        std::cout << "\n=== N = " << N << " — loading " << file << " ...\n";
        if (!load_txt_ints(file, base)) {
            std::cout << "Input file not found → skipping N=" << N << "\n";
            continue;
        }
        std::cout << "Loaded " << base.size() << " integers.\n";

        auto r1 = run_alg("quicksort", [](i32* a, int n, Counters& c) { quicksort(a, n, c); }, base);
        print_row(r1); write_csv_row(csv, r1);

        auto r2 = run_alg("heapsort", [](i32* a, int n, Counters& c) { heapsort(a, n, c); }, base);
        print_row(r2); write_csv_row(csv, r2);

        try {
            auto r3 = run_alg("mergesort", [](i32* a, int n, Counters& c) { mergesort_bottomup(a, n, c); }, base);
            print_row(r3); write_csv_row(csv, r3);
        }
        catch (const std::bad_alloc&) {
            std::cerr << "mergesort skipped at N=" << N << " (insufficient RAM)\n";
        }
        std::fflush(csv);
    }
    std::fclose(csv);
    std::cout << "\nSaved results.csv\n";
    return 0;
}
