// game.cpp - a fake game loop instrumented with Tracy (v0.11.1).  Each frame: physics, AI, render.
// Every 60th frame an "autosave" serialises the world state, which is the stutter Lab 8 hunts for.
// Built with -DASYNC_SAVE, the frame only copies a snapshot and a background thread does the save.
#include <tracy/Tracy.hpp>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

struct Particle { float x, y, vx, vy; };

static void physics(std::vector<Particle>& ps, float dt) {
    ZoneScopedN("physics");
    for (auto& p : ps) {
        p.vy -= 9.8f * dt;
        p.x += p.vx * dt; p.y += p.vy * dt;
        if (p.y < 0) { p.y = -p.y; p.vy = -p.vy * 0.9f; }
    }
}

static int ai(const std::vector<Particle>& ps) {
    ZoneScopedN("ai");
    int near = 0;                                   // count close pairs among the first 600 particles
    for (int i = 0; i < 600; i++)
        for (int j = i + 1; j < 600; j++) {
            float dx = ps[i].x - ps[j].x, dy = ps[i].y - ps[j].y;
            near += dx * dx + dy * dy < 1.0f;
        }
    return near;
}

static double render(const std::vector<Particle>& ps) {
    ZoneScopedN("render");
    double acc = 0;
    for (int pass = 0; pass < 6; pass++)
        for (auto& p : ps) acc += std::sin(p.x * 0.01 + pass) * std::cos(p.y * 0.01);
    return acc;
}

static size_t autosave(const std::vector<Particle>& ps) {
    ZoneScopedN("autosave");
    std::string out;
    {
        ZoneScopedN("serialise");
        char buf[96];
        for (auto& p : ps) { snprintf(buf, sizeof buf, "%.6f %.6f %.6f %.6f\n", p.x, p.y, p.vx, p.vy); out += buf; }
    }
    std::vector<std::string> lines;
    {
        ZoneScopedN("sort lines");
        size_t s = 0;
        for (size_t e; (e = out.find('\n', s)) != std::string::npos; s = e + 1) lines.emplace_back(out, s, e - s);
        std::sort(lines.begin(), lines.end());
    }
    return lines.size();
}

int main() {
    std::vector<Particle> ps(60000);
    for (size_t i = 0; i < ps.size(); i++) ps[i] = { float(i % 1000), float(i / 1000), float(i % 7) - 3, 0 };
    const auto budget = std::chrono::microseconds(16667);           // 60 frames per second
    long sum = 0;
#ifdef ASYNC_SAVE
    std::thread saver;
#endif
    for (int frame = 1; frame <= 300; frame++) {
        auto start = std::chrono::steady_clock::now();
        physics(ps, 1.0f / 60);
        sum += ai(ps);
        sum += long(render(ps));
#ifdef ASYNC_SAVE
        if (frame % 60 == 0) {
            if (saver.joinable()) saver.join();
            std::vector<Particle> snap;
            { ZoneScopedN("snapshot"); snap = ps; }
            saver = std::thread([s = std::move(snap)] { tracy::SetThreadName("saver"); autosave(s); });
        }
#else
        if (frame % 60 == 0) sum += long(autosave(ps));
#endif
        auto used = std::chrono::steady_clock::now() - start;
        double used_ms = std::chrono::duration<double, std::milli>(used).count();
        TracyPlot("frame work ms", used_ms);
        if (used < budget) {
            ZoneScopedN("idle (vsync wait)");
            std::this_thread::sleep_for(budget - used);
        }
        FrameMark;
    }
#ifdef ASYNC_SAVE
    if (saver.joinable()) saver.join();
#endif
    printf("checksum %ld\n", sum);
}
