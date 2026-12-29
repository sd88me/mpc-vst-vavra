// Reuse the SDK host's VST loading and lifecycle sequence.
#define main sdk_main
#include "host_sim.cpp"
#undef main

#include <array>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstring>
#include <map>
#include <optional>
#include <thread>
#include <dirent.h>
#include <sys/resource.h>

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

struct Audio {
    double sum = 0, peak = 0;
    long onset = -1, clipped = 0, zeroBlocks = 0;
};

static double cpu(clockid_t type) {
    timespec t{};
    clock_gettime(type, &t);
    return t.tv_sec + 1e-9 * t.tv_nsec;
}

static std::map<std::string, long> workers() {
    std::map<std::string, long> result;
    auto* directory = opendir("/proc/self/task");
    if (!directory) return result;
    while (auto* task = readdir(directory)) {
        if (task->d_name[0] < '0' || task->d_name[0] > '9') continue;
        const auto path = std::string("/proc/self/task/") + task->d_name + "/stat";
        FILE* file = std::fopen(path.c_str(), "r");
        if (!file) continue;
        char line[2048];
        if (std::fgets(line, sizeof line, file)) {
            const auto open = std::strchr(line, '(');
            const auto close = std::strrchr(line, ')');
            long user = 0, system = 0;
            if (open && close && std::sscanf(close + 2,
                "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %ld %ld", &user, &system) == 2)
                result[std::string(open + 1, close)] += user + system;
        }
        std::fclose(file);
    }
    closedir(directory);
    return result;
}

static std::optional<unsigned> drops(Plug& p) {
    unsigned value = 0;
    if (std::sscanf(getStr(p.e, effGetParamDisplay, 11).c_str(), "DROPOUTS %u", &value) == 1)
        return value;
    return std::nullopt;
}

static void midiEvent(Plug& p, int status, int data1, int data2, int offset = 0) {
    VstMidiEvent midi{};
    midi.type = kVstMidiType;
    midi.byteSize = sizeof midi;
    midi.deltaFrames = offset;
    midi.midiData[0] = status;
    midi.midiData[1] = data1;
    midi.midiData[2] = data2;
    VstEvents events{};
    events.numEvents = 1;
    events.events[0] = reinterpret_cast<VstEvent*>(&midi);
    disp(p.e, effProcessEvents, 0, 0, &events);
}

static void chord(Plug& p, int velocity, int offset = 0) {
    for (int pitch : {48, 55, 60, 64, 67, 72})
        midiEvent(p, velocity ? 0x90 : 0x80, pitch, velocity, offset);
}

static Clock::duration audio(Plug& p, int frames, long start, Audio* stats) {
    float left[2048]{}, right[2048]{};
    float* outputs[] = {left, right};
    const auto begin = Clock::now();
    p.e->processReplacing(p.e, nullptr, outputs, frames);
    const auto elapsed = Clock::now() - begin;
    if (!stats) return elapsed;
    double peak = 0;
    for (int i = 0; i < frames; ++i) {
        const double level = std::max(std::abs(left[i]), std::abs(right[i]));
        if (!std::isfinite(left[i]) || !std::isfinite(right[i])) std::abort();
        if (level > 0.004 && stats->onset < 0) stats->onset = start + i;
        stats->sum += (double(left[i]) * left[i] + double(right[i]) * right[i]) / 2;
        stats->clipped += (std::abs(left[i]) >= 1) + (std::abs(right[i]) >= 1);
        peak = std::max(peak, level);
    }
    stats->peak = std::max(stats->peak, peak);
    stats->zeroBlocks += peak < 1e-7;
    return elapsed;
}

static bool ready(Plug& p, const char* path, int rate, int frames) {
    p.path = path;
    Report report;
    const auto start = Clock::now();
    if (!mpcLoad(p, report, rate, frames)) return false;
    if (p.e->numInputs != 0 || p.e->numOutputs != 2 || p.e->numParams <= 11) {
        std::fprintf(stderr, "Expected the Vavra instrument's I/O and parameter layout\n");
        mpcClose(p);
        return false;
    }
    mpcPrepare(p, rate, frames);
    for (int i = 0; i < 400; ++i) {
        const auto status = getStr(p.e, effGetParamDisplay, 10);
        if (status.find("Ready") != std::string::npos) {
            std::printf("READY %.3f\n", std::chrono::duration<double>(Clock::now() - start).count());
            return true;
        }
        if (status.find("No microQ") != std::string::npos || status.find("fail") != std::string::npos) break;
        std::this_thread::sleep_for(50ms);
    }
    mpcClose(p);
    return false;
}

static bool positiveInt(const char* text, int& value) {
    const auto end = text + std::strlen(text);
    const auto parsed = std::from_chars(text, end, value);
    return parsed.ec == std::errc{} && parsed.ptr == end && value > 0;
}

int main(int argc, char** argv) {
    std::setvbuf(stdout, nullptr, _IOLBF, 0);
    if (argc != 7) {
        std::fprintf(stderr, "Usage: %s <plugin.so> <paused|idle|held|patches> <1|2 instances> <seconds> <rate> <block frames>\n", argv[0]);
        return 2;
    }
    const std::string mode = argv[2];
    int count, seconds, rate, frames;
    if (mode != "paused" && mode != "idle" && mode != "held" && mode != "patches") return 2;
    if (!positiveInt(argv[3], count) || !positiveInt(argv[4], seconds) ||
        !positiveInt(argv[5], rate) || !positiveInt(argv[6], frames) ||
        count > 2 || rate < 1000 || frames > 2048) return 2;
    const long total = seconds * long(rate) / frames;
    if (mode != "paused" && !total) return 2;
    const long patchInterval = std::max(2L, 2L * rate / frames);
    const long retrigger = std::max(1L, rate / (3L * frames));
    installCrashHandlers();
    std::array<Plug, 2> plugs;
    for (int i = 0; i < count; ++i) {
        if (ready(plugs[i], argv[1], rate, frames)) continue;
        for (int j = 0; j < i; ++j) mpcClose(plugs[j]);
        return 3;
    }
    const auto period = std::chrono::duration<double>(double(frames) / rate);
    const long warmup = 2L * rate / frames;
    const auto warmStart = Clock::now();
    for (long block = 0; block < warmup; ++block) {
        for (int i = 0; i < count; ++i) audio(plugs[i], frames, 0, nullptr);
        g.samplePos += frames;
        std::this_thread::sleep_until(warmStart + period * (block + 1));
    }
    std::optional<unsigned> beforeDrops[2];
    for (int i = 0; i < count; ++i) beforeDrops[i] = drops(plugs[i]);
    bool ok = true;
    std::vector<double> timings;
    if (mode != "paused") timings.reserve(total);
    Audio levels[2]{};
    long renderLate = 0, cycleLate = 0;
    rusage before{}, after{};
    const auto beforeWorkers = workers();
    getrusage(RUSAGE_SELF, &before);
    const double process = cpu(CLOCK_PROCESS_CPUTIME_ID), driver = cpu(CLOCK_THREAD_CPUTIME_ID);
    const auto start = Clock::now();
    if (mode == "paused") std::this_thread::sleep_for(std::chrono::seconds(seconds));
    else for (long block = 0; block < total; ++block) {
        const auto cycle = start + period * block;
        if ((mode == "held" || mode == "patches") && block == 0)
            for (int i = 0; i < count; ++i) chord(plugs[i], 100);
        if (mode == "patches" && block >= patchInterval) {
            if (block % patchInterval == 0)
                for (int i = 0; i < count; ++i) {
                    chord(plugs[i], 0);
                    midiEvent(plugs[i], 0xc0, block / patchInterval % 4, 0);
                }
            if (block % patchInterval == retrigger)
                for (int i = 0; i < count; ++i) chord(plugs[i], 100);
        }
        Clock::duration elapsed{};
        for (int i = 0; i < count; ++i) elapsed += audio(plugs[i], frames, block * frames, &levels[i]);
        const auto end = Clock::now();
        timings.push_back(std::chrono::duration<double, std::micro>(elapsed).count());
        renderLate += elapsed > period;
        cycleLate += end > cycle + period;
        g.samplePos += frames;
        std::this_thread::sleep_until(cycle + period);
    }
    const double wall = std::chrono::duration<double>(Clock::now() - start).count();
    const double processPct = 100 * (cpu(CLOCK_PROCESS_CPUTIME_ID) - process) / wall;
    const double driverPct = 100 * (cpu(CLOCK_THREAD_CPUTIME_ID) - driver) / wall;
    getrusage(RUSAGE_SELF, &after);
    const auto afterWorkers = workers();
    std::sort(timings.begin(), timings.end());
    std::printf("RESULT mode=%s instances=%d rate=%d frames=%d wall=%.4f cpu=%.3f driver=%.3f cs_per_s=%.1f involuntary_per_s=%.1f",
        mode.c_str(), count, rate, frames, wall, processPct, driverPct,
        (after.ru_nvcsw - before.ru_nvcsw) / wall, (after.ru_nivcsw - before.ru_nivcsw) / wall);
    if (!timings.empty()) std::printf(" p99_us=%.2f max_us=%.2f late=%ld cycle_late=%ld",
        timings[(timings.size() - 1) * 99 / 100], timings.back(), renderLate, cycleLate);
    std::puts("");
    for (const auto& entry : beforeWorkers) {
        const auto it = afterWorkers.find(entry.first);
        if (it != afterWorkers.end())
            std::printf("WORKER %s %.2f\n", entry.first.c_str(), 100.0 * (it->second - entry.second) / (sysconf(_SC_CLK_TCK) * wall));
    }
    for (int i = 0; i < count; ++i) {
        const auto& a = levels[i];
        const auto afterDrops = drops(plugs[i]);
        const double rms = total ? std::sqrt(a.sum / (double(total) * frames)) : 0;
        std::printf("AUDIO %d rms=%.6f peak=%.6f onset_ms=%.2f clipped=%ld zero_blocks=%ld", i,
            rms, a.peak, a.onset < 0 ? -1.0 : 1000.0 * a.onset / rate, a.clipped, a.zeroBlocks);
        if (mode == "held" || mode == "patches") ok &= a.onset >= 0;
        if (beforeDrops[i] && afterDrops) {
            std::printf(" drops=%u\n", *afterDrops - *beforeDrops[i]);
        } else {
            std::puts(" drops=unavailable");
            ok = false;
        }
    }
    for (int i = 0; i < count; ++i) mpcClose(plugs[i]);
    return ok ? 0 : 1;
}
