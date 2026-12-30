#pragma once
// Optional diagnostics for VicePresence 0.10.5 (VicePresence.log).
// Bounded memory: a fixed histogram and a fixed ring of lines. The game thread never writes
// files and never waits: it records into plain counters and hands lines over with try_lock.
// The Discord thread writes the file in batches. With the log off every call returns at once.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <atomic>
#include <cstdio>
#include <ctime>
#include <mutex>
#include <string>
#include <string_view>
namespace vp {
// Processing time per tick in microseconds: 10 us buckets up to 1 ms, 250 us buckets up to 20 ms.
struct Histogram {
    static constexpr int fine = 100, coarse = 76, buckets = fine + coarse + 1;
    std::array<uint32_t, buckets> counts{};
    uint64_t sum = 0; uint32_t max = 0, n = 0;
    static int bucket(uint32_t us) { return us < 1000 ? int(us / 10) : us < 20000 ? fine + int((us - 1000) / 250) : buckets - 1; }
    static uint32_t upper(int b) { return b < fine ? uint32_t(b + 1) * 10 : b < buckets - 1 ? 1000 + uint32_t(b - fine + 1) * 250 : UINT32_MAX; }
    void add(uint32_t us) { ++counts[size_t(bucket(us))]; sum += us; if (us > max) max = us; ++n; }
    // Upper bound of the bucket holding the p-th percentile (conservative), capped at max.
    uint32_t percentile(double p) const {
        if (!n) return 0;
        uint64_t want = uint64_t(p / 100.0 * n + 0.999999), seen = 0;
        if (want < 1) want = 1;
        for (int b = 0; b < buckets; ++b) { seen += counts[size_t(b)]; if (seen >= want) return std::min(upper(b), max); }
        return max;
    }
    uint32_t average() const { return n ? uint32_t(sum / n) : 0; }
    void clear() { *this = {}; }
};

struct LogRing {
    struct Line { int64_t at = 0; char text[200]{}; };
    static constexpr size_t capacity = 64;
    std::array<Line, capacity> lines{};
    size_t head = 0, count = 0;
    uint32_t dropped = 0; std::atomic<uint32_t> busyDrops{0};
    std::mutex mu;
    std::atomic_bool on{false};
    // wait=false on the game thread: a busy ring drops the line instead of blocking.
    void push(std::string_view s, bool wait) {
        if (!on.load(std::memory_order_relaxed)) return;
        std::unique_lock<std::mutex> l(mu, std::defer_lock);
        if (wait) l.lock(); else if (!l.try_lock()) { busyDrops.fetch_add(1,std::memory_order_relaxed); return; }
        if (!on.load(std::memory_order_relaxed)) return;
        auto& line = lines[(head + count) % capacity];
        if (count == capacity) { head = (head + 1) % capacity; ++dropped; } else ++count;
        line.at = int64_t(std::time(nullptr));
        size_t n = std::min(s.size(), sizeof line.text - 1);
        // Do not end a truncated record in the middle of a UTF-8 character.
        if(n<s.size())while(n&&(static_cast<unsigned char>(s[n])&0xc0)==0x80)--n;
        if(n)std::memcpy(line.text, s.data(), n);
        line.text[n] = 0;
    }
    // Takes the pending lines as text, oldest first. Called on the Discord thread.
    std::string drain() {
        std::array<Line,capacity> batch{}; size_t n=0; uint32_t lost=0;
        { std::lock_guard<std::mutex> l(mu);
          n=count; lost=dropped; dropped=0;
          for(size_t i=0;i<n;++i)batch[i]=lines[(head+i)%capacity];
          head=count=0; }
        const auto busy=busyDrops.exchange(0,std::memory_order_relaxed);
        std::string out;
        if(n)out.reserve(n*(sizeof lines[0].text+28));
        if(lost)out+="[--:--:--] "+std::to_string(lost)+" lineas descartadas (registro lleno)\r\n";
        if(busy)out+="[--:--:--] "+std::to_string(busy)+" lineas descartadas (registro ocupado)\r\n";
        for(size_t i=0;i<n;++i){
            const auto& line=batch[i];
            std::time_t t = std::time_t(line.at); std::tm tm{};
#ifdef _WIN32
            localtime_s(&tm, &t);
#else
            localtime_r(&t, &tm);
#endif
            char stamp[64]; std::snprintf(stamp, sizeof stamp, "[%04d-%02d-%02d %02d:%02d:%02d] ", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
            out += stamp; out += line.text; out += "\r\n";
        }
        return out;
    }
};

// Worker-only staging. Retain a failed batch until a subsequent successful append.
// The ring itself bounds new messages while this batch is pending; no unbounded queue.
struct LogBatch {
    std::string text;
    bool pending() const noexcept { return !text.empty(); }
    void stage(LogRing& ring) { if (!pending()) text=ring.drain(); }
    template<class Append> bool write(Append&& append) {
        if (!pending()) return true;
        if (!append(std::string_view(text))) return false;
        text.clear();
        return true;
    }
};

// Opt-in phase attribution: fixed counters, no allocations or logging in the
// tick. Peak stages are from the SAME longest measured tick, not independent maxima.
enum TickPhase : size_t { PreludePhase, MenuPhase, ControlPhase, SamplePhase, PublishPhase, PhaseCount };
struct PhaseWindow {
    std::array<uint64_t,PhaseCount> max{},peak{};
    uint64_t ticks=0,overBudget=0,menuTicks=0,peakNs=0;
    bool peakMenu=false;
    void record(const std::array<uint64_t,PhaseCount>& ns,bool menu,uint64_t budgetNs) noexcept {
        uint64_t total=0;
        for(size_t i=0;i<PhaseCount;++i){total+=ns[i];max[i]=std::max(max[i],ns[i]);}
        ++ticks;if(menu)++menuTicks;if(total>=budgetNs)++overBudget;
        if(total>peakNs){peakNs=total;peak=ns;peakMenu=menu;}
    }
};

// Only measured when bPerf is active. The closed menu still reads its
// configured keys every tick, including very short presses.
struct KeyTiming {
    uint64_t reads=0,ns=0,maxNs=0;
    void record(uint64_t elapsed,uint64_t count) noexcept {
        reads+=count;ns+=elapsed;maxNs=std::max(maxNs,elapsed);
    }
};

// Per-window counters kept by the game thread. Summarised every 'period' into one log line.
struct PerfWindow {
    Histogram hist;
    uint64_t natives0 = 0, deferred0 = 0, spread0 = 0, hits0 = 0;
    // Formats the summary line and starts a new window.
    std::string summary(uint64_t natives, uint64_t deferred, uint64_t spread, uint64_t hits, double seconds) {
        char buf[200];
        std::snprintf(buf, sizeof buf, "perf %.0fs: ticks=%u medio=%uus max=%uus p99=%uus p95=%uus nativas=%llu aplazadas=%llu repartidas=%llu cache=%llu",
            seconds, hist.n, hist.average(), hist.max, hist.percentile(99.0), hist.percentile(95.0), (unsigned long long)(natives - natives0),
            (unsigned long long)(deferred - deferred0), (unsigned long long)(spread - spread0), (unsigned long long)(hits - hits0));
        hist.clear(); natives0 = natives; deferred0 = deferred; spread0 = spread; hits0 = hits;
        return buf;
    }
};
}
