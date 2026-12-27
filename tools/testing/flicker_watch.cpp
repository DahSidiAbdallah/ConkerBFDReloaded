// What flicker_watch.py runs: WIDTH HEIGHT FRAMES, then the frames (RGB bytes) from standard input. Writes a byte for each pixel and
// frame but the first and last: how much it blinked there (brighter, or darker, than in the frames before and after it, once each
// small square is lined up with where it was and will be).
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <vector>
typedef std::vector<float> Plane;
static int W, H; static const int B = 16, Around = 8;
static float at(const Plane &p, int w, int h, int x, int y) { return p[size_t(std::clamp(y, 0, h - 1)) * w + std::clamp(x, 0, w - 1)]; }
static float cost(const Plane &a, const Plane &b, int w, int h, int x0, int y0, int x1, int y1, float dx, float dy, int step, float stop) {
    const int ix = int(std::floor(dx)), iy = int(std::floor(dy)); const float u = dx - ix, v = dy - iy; float sum = 0;
    for (int y = y0; y < y1; y += step) {
        for (int x = x0; x < x1; x += step) {
            float q = at(b, w, h, x + ix, y + iy);
            if (u != 0 || v != 0) q = (q * (1 - u) + at(b, w, h, x + ix + 1, y + iy) * u) * (1 - v) + (at(b, w, h, x + ix, y + iy + 1) * (1 - u) + at(b, w, h, x + ix + 1, y + iy + 1) * u) * v;
            sum += std::fabs(q - at(a, w, h, x, y));
        }
        if (sum > stop) return sum;
    }
    return sum;
}
int main(int, char **argv) {
    W = atoi(argv[1]); H = atoi(argv[2]); const int n = atoi(argv[3]);
    std::vector<std::vector<uint8_t>> f(n, std::vector<uint8_t>(size_t(W) * H * 3)); std::vector<Plane> grey(n), small(n); const int w = W / 4, h = H / 4;
    for (auto &x : f) if (fread(x.data(), 1, x.size(), stdin) != x.size()) return 1;
    for (int i = 0; i < n; i++) {
        grey[i].resize(size_t(W) * H); small[i].assign(size_t(w) * h, 0);
        for (size_t k = 0; k < grey[i].size(); k++) grey[i][k] = f[i][k * 3] * 0.3f + f[i][k * 3 + 1] * 0.59f + f[i][k * 3 + 2] * 0.11f;
        for (int y = 0; y < h * 4; y++) for (int x = 0; x < w * 4; x++) small[i][size_t(y / 4) * w + x / 4] += grey[i][size_t(y) * W + x] / 16;
    }
    std::vector<std::vector<uint8_t>> out(n - 2, std::vector<uint8_t>(size_t(W) * H));
    std::vector<std::thread> threads;
    for (int t = 0; t < 6; t++) threads.emplace_back([&, t] {
        for (int i = 1 + t; i < n - 1; i += 6) for (int by = 0; by < H; by += B) for (int bx = 0; bx < W; bx += B) {
            float m[2][2], wrong = 0; const int x0 = std::max(bx - Around, 0), y0 = std::max(by - Around, 0), x1 = std::min(bx + B + Around, W), y1 = std::min(by + B + Around, H);
            for (int s = 0; s < 2; s++) {
                const int o = s ? i + 1 : i - 1; float best = 1e9f, X = 0, Y = 0;
                for (int r = 0; r <= 24; r++) for (int dy = -std::min(r, 12); dy <= std::min(r, 12); dy++) for (int dx = -r; dx <= r; dx += (std::abs(dy) == r || r == 0) ? 1 : 2 * r) {
                    const float e = 0.3f * r, c = e + cost(small[i], small[o], w, h, std::max(bx / 4 - 5, 0), std::max(by / 4 - 5, 0), std::min(bx / 4 + 9, w), std::min(by / 4 + 9, h), dx, dy, 1, best);
                    if (c < best) { best = c; X = dx * 4; Y = dy * 4; }
                }
                for (float st : { 2.0f, 1.0f, 0.5f, 0.25f }) {
                    const float cx = X, cy = Y; best = 1e9f;
                    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { const float c = cost(grey[i], grey[o], W, H, x0, y0, x1, y1, cx + dx * st, cy + dy * st, 1, best); if (c < best) { best = c; X = cx + dx * st; Y = cy + dy * st; } }
                }
                m[s][0] = X; m[s][1] = Y; wrong = std::max(wrong, best / ((x1 - x0) * (y1 - y0)));
            }
            if (wrong > 30) continue; // couldn't be followed
            for (int y = by; y < std::min(by + B, H); y++) for (int x = bx; x < std::min(bx + B, W); x++) {
                float most = 0;
                for (int c = 0; c < 3; c++) {
                    float d[2];
                    for (int s = 0; s < 2; s++) {
                        const auto &q = f[s ? i + 1 : i - 1]; const float px = x + m[s][0], py = y + m[s][1]; const int ix = int(std::floor(px)), iy = int(std::floor(py)); const float u = px - ix, v = py - iy;
                        auto g = [&](int X, int Y) { return float(q[(size_t(std::clamp(Y, 0, H - 1)) * W + std::clamp(X, 0, W - 1)) * 3 + c]); };
                        d[s] = f[i][(size_t(y) * W + x) * 3 + c] - ((g(ix, iy) * (1 - u) + g(ix + 1, iy) * u) * (1 - v) + (g(ix, iy + 1) * (1 - u) + g(ix + 1, iy + 1) * u) * v);
                    }
                    if (d[0] * d[1] > 0) most = std::max(most, std::min(std::fabs(d[0]), std::fabs(d[1])));
                }
                out[i - 1][size_t(y) * W + x] = uint8_t(most);
            }
        }
    });
    for (auto &t : threads) t.join();
    for (auto &x : out) fwrite(x.data(), 1, x.size(), stdout);
}
