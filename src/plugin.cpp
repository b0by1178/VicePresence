// VicePresence 0.9.1 "Precision & Privacy Update" by b0by1178.
// Discord Rich Presence for GTA VI through ViceHook 0.35.0 (VISE plugin ABI 1.1).
//
// Threads:
//  - ViceHook script tick (on_tick): the only thread that calls natives and the menu. It never
//    waits: it hands snapshots and saved settings over with try_lock (publish) and leaves file and
//    pipe work to the worker. A static TickGate (lifecycle.hpp) keeps a late tick away from freed state.
//  - Worker (run): Discord IPC, activity JSON, reconnect backoff and the optional log file.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <atomic>
#include <condition_variable>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <thread>
#include "game.hpp"
#include "menu.hpp"
#include "diag.hpp"
#include "lifecycle.hpp"

namespace vp {
struct Pipe {
    HANDLE h = INVALID_HANDLE_VALUE, event = nullptr; std::atomic_bool& stop;
    explicit Pipe(std::atomic_bool& s) : stop(s) { event = CreateEventW(nullptr, TRUE, FALSE, nullptr); } // reused for every read and write
    ~Pipe() { close(); if (event) CloseHandle(event); }
    void close() { if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); h = INVALID_HANDLE_VALUE; } }
    bool open(int index) {
        close(); std::wstring name = L"\\\\.\\pipe\\discord-ipc-" + std::to_wstring(index);
        h = CreateFileW(name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
        return h != INVALID_HANDLE_VALUE;
    }
    bool io(bool write, void* buffer, DWORD len, Clock::time_point deadline, bool stopping = false) {
        if (!event) return false;
        auto p = static_cast<unsigned char*>(buffer);
        while (len) {
            if (Clock::now() >= deadline || (!stopping && stop.load())) return false;
            ResetEvent(event);
            OVERLAPPED ov{}; ov.hEvent = event;
            DWORD done = 0; BOOL ok = write ? WriteFile(h, p, len, &done, &ov) : ReadFile(h, p, len, &done, &ov);
            if (!ok && GetLastError() == ERROR_IO_PENDING) {
                while (true) {
                    DWORD w = WaitForSingleObject(event, 50);
                    if (w == WAIT_OBJECT_0) { ok = GetOverlappedResult(h, &ov, &done, FALSE); break; }
                    if (w != WAIT_TIMEOUT || Clock::now() >= deadline || (!stopping && stop.load())) {
                        CancelIoEx(h, &ov); GetOverlappedResult(h, &ov, &done, TRUE); ok = FALSE; break;
                    }
                }
            }
            if (!ok || !done || done > len) return false;
            p += done; len -= done;
        }
        return true;
    }
    bool send(uint32_t op, const std::string& body, Clock::time_point deadline, bool stopping = false) {
        if (body.size() > 65536) return false;
        uint32_t hdr[2] = {op, uint32_t(body.size())};
        return io(true, hdr, 8, deadline, stopping) && (body.empty() || io(true, const_cast<char*>(body.data()), DWORD(body.size()), deadline, stopping));
    }
    bool receive(uint32_t& op, std::string& body, Clock::time_point deadline, bool stopping = false) {
        uint32_t hdr[2]{};
        if (!io(false, hdr, 8, deadline, stopping) || hdr[1] > 65536) return false;
        op = hdr[0]; body.resize(hdr[1]); return body.empty() || io(false, body.data(), DWORD(body.size()), deadline, stopping);
    }
    bool await(std::string_view nonce, Clock::time_point d, bool stopping = false) {
        std::string body;
        while (Clock::now() < d) {
            uint32_t op; if (!receive(op, body, d, stopping)) return false;
            if (op == 2) return false;
            if (op == 3) { if (!send(4, body, d, stopping)) return false; continue; }
            if (op != 1) continue;
            auto j = Json::parse(body, nullptr, false);
            if (!j.is_object()) continue;
            try {
                if (nonce.empty()) { if (ready(j)) return true; if (has_string(j, "evt", "ERROR")) return false; }
                else if (has_string(j, "nonce", nonce)) return ack(j, nonce);
            } catch (...) { return false; }
        }
        return false;
    }
    // Idle pipe handling: consume unsolicited events, answer pings, notice a disconnect.
    bool pump() {
        DWORD available = 0; if (!PeekNamedPipe(h, nullptr, 0, nullptr, &available, nullptr)) return false;
        if (!available) return true;
        uint32_t op; std::string body; auto d = Clock::now() + 1500ms;
        if (!receive(op, body, d) || op == 2) return false;
        if (op == 3) return send(4, body, d);
        return true;
    }
};
inline int64_t process_start() {
    FILETIME c{}, e{}, k{}, u{};
    if (GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u)) {
        ULARGE_INTEGER t{}; t.LowPart = c.dwLowDateTime; t.HighPart = c.dwHighDateTime;
        constexpr uint64_t epoch = 116444736000000000ULL;
        if (t.QuadPart >= epoch) return int64_t((t.QuadPart - epoch) / 10000000ULL);
    }
    return int64_t(std::time(nullptr));
}
inline int64_t ms(Clock::time_point t) { return std::chrono::duration_cast<std::chrono::milliseconds>(t.time_since_epoch()).count(); }
static TickGate gate; // static storage: outlives the State, see lifecycle.hpp
inline const char* modeName(Mode m) {
    static const char* names[] = {"sin determinar", "menu principal", "cargando", "jugando", "pausa", "eliminado", "mapa", "cambio de personaje", "cinematica", "menu de mods"};
    return names[size_t(m)];
}

struct State {
    const vise_host_api_v1* host;
    Config base; Options baseOptions;
    Preferences prefs;
    std::filesystem::path settings, logFile;
    Menu menu;
    Sampler sampler;
    LogRing ring;
    PerfWindow perf;
    HookVersion hookVersion = nullptr;
    // Shared with the worker; guarded by mu.
    std::mutex mu; std::condition_variable cv;
    Preferences sharedPrefs; uint64_t cfgVersion=1;
    Snapshot shared;
    bool saveQueued=false; // user file to write, handed to the worker
    std::atomic_bool cfgChanged{false}, snapChanged{false}, stop{false}, acknowledged{false}, discordUp{false}, saveFailed{false};
    std::atomic<int64_t> heartbeat{0}; // steady ms of the last game tick (every tick), 0 = none yet
    std::thread worker; std::atomic<int64_t> start{process_start()};
    vise_handle_t tick_handle{};
    // Game thread only.
    bool started = false, keyChecked = false, zoneSeen = false, pending = false, perfOn = false, suspendDown = true, lastUp = false;
    bool quickPrivacy=false;
    bool outQueued=false, timerQueued=false; std::atomic_bool persistFailed{false}; // a Save not yet handed to the worker
    Mode loggedMode = Mode::Uncertain;
    Clock::time_point perfStart{};
    struct Report { PerfWindow window; uint64_t natives=0,deferred=0,spread=0,hits=0; double seconds=0;
        std::array<uint64_t,TaskCount> ns{},calls{},max{}; uint64_t idle=0,active=0; uint8_t tier=0; };
    Report outReport, sharedReport; bool reportPending=false, reportReady=false;
    uint64_t missionAddr = 0; int missionState = 0; Clock::time_point missionRetry{};

    State(const vise_host_api_v1* h, Config c, const std::filesystem::path& ini)
        : host(h), base(std::move(c)), settings(ini.parent_path() / L"VicePresence.user.ini"), logFile(ini.parent_path() / L"VicePresence.log") {
        std::ifstream saved(settings, std::ios::binary);
        const bool hadFile = saved.good();
        Migration mig;
        prefs = Preferences::load(base, parse_ini(saved), &mig);
        saved.close();
        baseOptions=Options::from(base,false);
        sharedPrefs=prefs;
        sampler.h = host;
        if (auto mod = GetModuleHandleW(L"ViceHook.dll")) {
            menu.base = &base;
            menu.bind(mod, prefs.key, prefs.values[DiscretionKey]);
            sampler.hooks.label = proc<ReadLabel>(mod, "textLabelGet");
            sampler.hooks.money = proc<ReadBalance>(mod, "moneyGet");
            sampler.hooks.state = proc<ReadState>(mod, "gameState");
            sampler.hooks.inView = proc<InView>(mod, "gameInView");
            hookVersion = proc<HookVersion>(mod, "getHookVersion");
        }
        sampler.hooks.mission = &State::read_mission; sampler.hooks.missionUser = this;
        apply_runtime(Clock::now());
        diag_header(true);
        int stale = 0; for (auto& kv : base.v) if (obsolete_key(kv.first)) ++stale;
        if (stale) note(VISE_LOG_INFO, "VicePresence: " + std::to_string(stale) + " claves antiguas de VicePresence.ini se ignoran (ver CHANGELOG.md)");
        if (hadFile && mig.needed()) {
            // Keep a copy of the 0.7.x file once, then rewrite it without the removed options.
            std::error_code ec; auto backup = settings; backup += L".0.7.1.bak";
            if (!std::filesystem::exists(backup, ec)) std::filesystem::copy_file(settings, backup, ec);
            if (ec) note(VISE_LOG_WARN,"VicePresence: no se pudo respaldar el INI; migracion pospuesta");
            else if (write_prefs(prefs.serialize())) note(VISE_LOG_INFO, "VicePresence: VicePresence.user.ini migrado a 0.9.1 (" + std::to_string(mig.obsolete) + " claves obsoletas retiradas)");
        }
    }
    void log(vise_log_level_t level, std::string_view s) const { if (host && host->log) host->log(host->ctx, level, view(s)); }
    // ViceHook.log and, when enabled, VicePresence.log. Not for the per-tick path.
    void note(vise_log_level_t level, const std::string& s) { log(level, s); ring.push(s, true); }
    // wait=false on the game thread (a busy ring drops the line instead of blocking).
    void diag_header(bool wait) {
        if (!ring.on.load()) return;
        ring.push(std::string(kName) + " " + kVersion + " (" + kUpdate + ") por " + kAuthor, wait);
        ring.push("ViceHook " + (hookVersion ? hook_version(hookVersion()) : std::string("(version no disponible)")) +
                  " | host VISE ABI " + std::to_string(host->abi_major) + "." + std::to_string(host->abi_minor) + " | plugin ABI 1.1", wait);
        std::string missing;
        if (!sampler.hooks.state) missing += " gameState";
        if (!sampler.hooks.inView) missing += " gameInView";
        if (!sampler.hooks.money) missing += " moneyGet";
        if (!sampler.hooks.label) missing += " textLabelGet";
        if (!menu.available()) missing += " menu";
        ring.push(missing.empty() ? "Exportaciones de ViceHook: todas disponibles" : "Exportaciones de ViceHook ausentes:" + missing, wait);
        ring.push("Medicion de rendimiento: " + std::string(perfOn ? "activada" : "desactivada") + " | presupuesto " + std::to_string(sampler.opt.budgetUs) + " us/tick", wait);
    }
    // Settings that the game thread caches as plain values.
    void apply_runtime(Clock::time_point now) {
        auto options=baseOptions; const auto& p=prefs.values;
        options.enabled=p[Enabled]; options.privacy=p[Privacy]||quickPrivacy; options.autoPrivacy=p[AutoPrivacy];
        options.character=p[ShowCharacter]; options.wanted=p[ShowWanted]; options.mission=p[ShowMission]&&baseOptions.mission;
        // A base bMission=0 can be enabled by the menu unless the legacy memory switch explicitly forbids it.
        options.mission=p[ShowMission] && !p[Spoiler] && base.flag("general.bMissionMemory");
        options.character=p[ShowCharacter]&&!p[Spoiler];
        options.zone=p[ShowZone];options.vehicle=p[ShowVehicle];options.money=p[ShowMoney];
        options.speed=p[ExtraSpeed];options.vehicleType=p[ExtraType];options.driveTime=p[ExtraDrive];
        options.gameClock=p[ExtraClock];options.weather=p[ExtraWeather];options.weapon=p[ExtraWeapon];
        options.adaptive=p[Adaptive];options.protection=p[Protection];
        options.profile(p[PerformanceMode]);
        sampler.configure(options,p[Perf],now);
        bool was=perfOn; perfOn=p[Perf]; suspendDown=p[Suspend];
        ring.on.store(p[Log]||p[Perf]);
        if(was!=perfOn || perfStart==Clock::time_point{}) {
            perf={};perfStart=now;
            perf.natives0=sampler.natives;perf.deferred0=sampler.deferred;perf.spread0=sampler.spread;perf.hits0=sampler.cacheHits;
            sampler.taskNs={};sampler.taskCalls={};sampler.taskMaxNs={};sampler.idleTicks=sampler.activeTicks=0;
        }
    }
    // Atomic replace of VicePresence.user.ini. Runs at init (migration) or on the worker, never on the game thread.
    bool write_prefs(const std::string& text) {
        auto tmp = settings; tmp += L".tmp." + std::to_wstring(GetCurrentProcessId());
        std::ofstream file(tmp, std::ios::binary | std::ios::trunc);
        file << text; file.close();
        if (!file || !MoveFileExW(tmp.c_str(), settings.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(tmp.c_str()); log(VISE_LOG_WARN, "VicePresence: fallo al guardar VicePresence.user.ini"); ring.push("Error: no se pudo guardar VicePresence.user.ini", true); return false;
        }
        return true;
    }
    // Worker side of "Save": the file write the game thread handed over.
    void store(const std::string& text) {
        bool ok=false;try{ok=write_prefs(text);}catch(...){} persistFailed.store(!ok); if(ok) {log(VISE_LOG_INFO,"VicePresence: ajustes guardados");ring.push("Ajustes guardados",true);} else saveFailed.store(true);
    }
    // Menu "Save" (game thread): applies the new settings at once and hands the file write to the
    // worker, so the game thread never touches the disk. Unchanged preferences are not written.
    bool save(const Preferences& p) {
        if(p==prefs&&!persistFailed.load())return true;
        const bool logWasOn=ring.on.load();
        prefs=p;if(!p.values[DiscretionKey])quickPrivacy=false;apply_runtime(Clock::now());
        if(!logWasOn)diag_header(false);
        pending=true;outQueued=true;
        publish();return true;
    }
    // The game thread hands over plain values only, with no allocation or blocking mutex.
    void publish() {
        if(!pending&&!outQueued&&!timerQueued&&!reportPending)return;
        std::unique_lock<std::mutex> lock(mu,std::try_to_lock);
        if(!lock.owns_lock())return;
        if(pending){shared=sampler.snap.visible();shared.discreet=quickPrivacy;snapChanged.store(true);pending=false;}
        if(outQueued){sharedPrefs=prefs;++cfgVersion;cfgChanged.store(true);saveQueued=true;outQueued=false;}
        if(timerQueued){++cfgVersion;cfgChanged.store(true);timerQueued=false;}
        if(reportPending){sharedReport=outReport;reportReady=true;reportPending=false;}
        lock.unlock();cv.notify_one();
    }
    // Mission flag of game build 1.0.2.1, read with ReadProcessMemory: no direct dereference,
    // a bad address fails cleanly. The address is resolved once and cached.
    static int read_mission(void* user) { return static_cast<State*>(user)->mission(); }
    int mission() {
        if (missionState < 0) return -2;
        if (!missionAddr) {
            auto now = Clock::now();
            if (now < missionRetry) return -1;
            if (!optional_abi(host) || !host->target_image) { missionState = -1; return -2; }
            vise_target_image_info_v1 im{}; im.size = sizeof(im);
            constexpr uint64_t rva = 0x09e40e38ULL;
            if (host->target_image(host->ctx, &im) != VISE_OK || !im.base_address) { missionRetry = now + 30s; return -1; }
            if (im.coff_timestamp != 0x6af783d4u || im.image_size <= rva || im.base_address > UINT64_MAX - rva || !im.build.data ||
                !supported_build({im.build.data, im.build.len}, im.coff_timestamp)) {
                missionState = -1; ring.push("Mision: version del juego no compatible, deteccion desactivada", false); return -2;
            }
            missionAddr = im.base_address + rva;
        }
        uint8_t b = 0; SIZE_T got = 0;
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(missionAddr), &b, 1, &got) || got != 1 || b > 1) return -1;
        return b;
    }
    static void VISE_CALL on_tick(void* user, double) noexcept {
        TickGate::Scope scope(gate, user);
        if (!scope.in) return; // a tick after shutdown or from an old registration: the state may be gone
        auto& s = *static_cast<State*>(user);
        const auto t0 = Clock::now();
        try {
            if (s.stop.load(std::memory_order_relaxed)) return;
            s.heartbeat.store(ms(t0), std::memory_order_relaxed); // every tick: the game thread is alive
            if (!s.keyChecked && s.menu.available()) {
                s.keyChecked = true;
                if (s.menu.busy(s.prefs.key)) {
                    auto message = std::string("VicePresence · ") + Preferences::keyName(s.prefs.key) +
                                   Words{" en uso. Revisa la tecla de apertura.", " in use. Check menu key.", " em uso. Confira a tecla de abertura."," utilisée. Vérifiez la touche du menu."," belegt. Menütaste prüfen."," занята. Проверьте клавишу меню."," は使用中です。キーを確認。"," occupato. Controlla il tasto menu."," zajęty. Sprawdź klawisz menu."}[size_t(s.prefs.lang())];
                    s.log(VISE_LOG_WARN, message);
                    if (s.menu.notice) s.menu.notice(message.c_str());
                }
                if(s.prefs.values[DiscretionKey]&&!s.menu.discretionKey){
                    const auto* message=Words{"VicePresence · Tecla de discreción en uso. Reasígnala.","VicePresence · Discretion key in use. Rebind it.","VicePresence · Tecla de discrição em uso.","VicePresence · Touche de discrétion utilisée.","VicePresence · Privatmodus-Taste belegt.","VicePresence · Клавиша приватности занята.","VicePresence · プライバシーキー使用中。","VicePresence · Tasto discrezione occupato.","VicePresence · Klawisz prywatności zajęty."}[s.prefs.lang()];
                    s.log(VISE_LOG_WARN,message);if(s.menu.notice)s.menu.notice(message);
                }
            }
            s.menu.confirmed = s.acknowledged.load(std::memory_order_relaxed);
            s.menu.frame(s.prefs,[&](const Preferences& p){return s.save(p);});
            if(s.menu.discretionRequested){
                s.menu.discretionRequested=false;
                s.quickPrivacy=!s.quickPrivacy;s.apply_runtime(t0);
                s.pending=true;
                if(s.menu.notice)s.menu.notice(s.quickPrivacy?
                    Words{"VicePresence · Discreción activada","VicePresence · Discretion on","VicePresence · Discrição ativa","VicePresence · Discrétion activée","VicePresence · Privatmodus an","VicePresence · Приватность включена","VicePresence · プライバシー有効","VicePresence · Discrezione attiva","VicePresence · Prywatność włączona"}[s.prefs.lang()]:
                    Words{"VicePresence · Discreción desactivada","VicePresence · Discretion off","VicePresence · Discrição inativa","VicePresence · Discrétion désactivée","VicePresence · Privatmodus aus","VicePresence · Приватность выключена","VicePresence · プライバシー無効","VicePresence · Discrezione disattiva","VicePresence · Prywatność wyłączona"}[s.prefs.lang()]);
            }
            if(s.menu.resetRequested){s.menu.resetRequested=false;s.start.store(int64_t(std::time(nullptr)));s.timerQueued=true;s.pending=true;}
            if (s.saveFailed.load(std::memory_order_relaxed) && s.saveFailed.exchange(false)) {
                const char* msg = Words{"VicePresence · No se pudo guardar VicePresence.user.ini. Revisa los permisos.",
                                        "VicePresence · Could not save VicePresence.user.ini. Check permissions.",
                                        "VicePresence · Não foi possível salvar o VicePresence.user.ini. Verifique as permissões.",
                                        "VicePresence · Échec de sauvegarde du fichier INI.",
                                        "VicePresence · INI konnte nicht gespeichert werden.",
                                        "VicePresence · Не удалось сохранить INI.",
                                        "VicePresence · INI の保存に失敗しました。",
                                        "VicePresence · Impossibile salvare il file INI.",
                                        "VicePresence · Nie udało się zapisać INI."}[size_t(s.prefs.lang())];
                if (s.menu.notice) s.menu.notice(msg);
            }
            const bool up = s.discordUp.load(std::memory_order_relaxed);
            if(up&&!s.lastUp){if(s.suspendDown){s.sampler.forget_player();s.sampler.snap.mode=Mode::Uncertain;s.pending=true;}s.sampler.schedule(t0);} // Discord is back: refresh everything, spread over ticks
            s.lastUp = up;
            if (should_sample(s.sampler.opt.enabled, up, s.suspendDown)) {
                if (s.sampler.tick(t0)) s.pending = true;
                if (s.sampler.snap.mode != s.loggedMode) {
                    s.loggedMode = s.sampler.snap.mode;
                    if (s.ring.on.load(std::memory_order_relaxed)) s.ring.push(modeName(s.loggedMode), false);
                }
                if (!s.zoneSeen && s.sampler.snap.zone && *s.sampler.snap.zone) { s.zoneSeen = true; s.log(VISE_LOG_INFO, "VicePresence: primera zona reconocida (aproximada)"); }
                if (!s.started) { s.started = true; s.log(VISE_LOG_INFO, "VicePresence: primer tick de juego"); }
            }
            if(s.pending&&!s.menu.owner&&s.sampler.snap.mode!=Mode::ModMenu){
                s.menu.lastGame=s.sampler.snap.visible();s.menu.lastGame.discreet=s.quickPrivacy;
            }
            s.publish();
            if (s.perfOn) {
                const auto us = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - t0).count();
                s.perf.hist.add(uint32_t(std::min<int64_t>(us, UINT32_MAX))); ++s.perf.ticks;
                if (t0 - s.perfStart >= 30s) {
                    s.outReport={s.perf,s.sampler.natives,s.sampler.deferred,s.sampler.spread,s.sampler.cacheHits,
                        std::chrono::duration<double>(t0-s.perfStart).count(),s.sampler.taskNs,s.sampler.taskCalls,s.sampler.taskMaxNs,s.sampler.idleTicks,s.sampler.activeTicks,s.sampler.protection.tier};
                    s.reportPending=true;s.perfStart=t0;s.perf={};s.perf.natives0=s.sampler.natives;s.perf.deferred0=s.sampler.deferred;
                    s.perf.spread0=s.sampler.spread;s.perf.hits0=s.sampler.cacheHits;
                    s.sampler.taskNs={};s.sampler.taskCalls={};s.sampler.taskMaxNs={};s.sampler.idleTicks=s.sampler.activeTicks=0;
                    s.publish();
                }
            }
        } catch (...) {
            s.menu.close(); s.log(VISE_LOG_WARN, "VicePresence: error de muestreo"); s.ring.push("Error: excepcion en el tick de juego", false);
        }
    }
    template <class Pred> void wait_until(std::chrono::milliseconds delay, Pred pred) {
        std::unique_lock<std::mutex> l(mu); cv.wait_for(l, delay, [&] { return stop.load() || pred(); });
    }
    void wait_config(std::chrono::milliseconds d) { wait_until(d, [&] { return cfgChanged.load(); }); }
    void wait_any(std::chrono::milliseconds d) { wait_until(d, [&] { return cfgChanged.load() || snapChanged.load() || reportReady; }); }
    void flush_log() {
        auto text = ring.drain();
        if (text.empty()) return;
        std::error_code ec;
        if (std::filesystem::file_size(logFile, ec) > 1024 * 1024 && !ec) {
            auto old = logFile; old.replace_extension(L".old.log");
            std::filesystem::remove(old,ec);ec.clear();std::filesystem::rename(logFile,old,ec);
        }
        std::ofstream f(logFile, std::ios::binary | std::ios::app);
        f << text;
    }
    void run() noexcept {
        Rate limiter;
        while(!stop.load()) {
            try { run_session(limiter); break; }
            catch(...) {
                acknowledged=false;discordUp=false;
                try { log(VISE_LOG_ERROR,"VicePresence: error IPC, reintento"); ring.push("IPC error: reintento",true); wait_config(5s); } catch(...) { break; }
            }
        }
    }
    void run_session(Rate& limiter) {
            Pipe pipe(stop); Backoff backoff;
            Json last, desired; Snapshot lastView; bool haveView = false, pendingSend = false, priority = false, connected = false, warned = false;
            Mode sentMode = Mode::Uncertain; Character sentWho = Character::Other; bool sentBackground=false,sentDiscreet=false; uint64_t sentVer=0;
            uint64_t seq = 0, lastVer = 0; Clock::time_point connectedAt{}, nextFlush = Clock::now() + 10s;
            auto nonce = [&] { return std::to_string(GetCurrentProcessId()) + "-" + std::to_string(++seq); };
            auto drop = [&](const char* why) {
                connected = false; acknowledged = false; discordUp = false; pipe.close();
                if (why) { log(VISE_LOG_WARN, why); ring.push(why, true); }
            };
            Config local; uint64_t applied=0;
            Preferences workerPrefs; bool saveNow=false, reportNow=false; Report report;
            bool enabled=true,autoPrivacy=false;int normalGap=15000;std::string appId;
            auto takeSave=[&]{saveNow=saveQueued;saveQueued=false;};
            auto logReport=[&]{
                ring.push(report.window.summary(report.natives,report.deferred,report.spread,report.hits,report.seconds),true);
                ring.push("perf idle="+std::to_string(report.idle)+" active="+std::to_string(report.active)+" protection="+std::to_string(report.tier),true);
                static constexpr const char* taskNames[]={"core","wanted","character","vehicle","mission","zone","money","speed","type","clock","weather","weapon","drivetime"};
                for(int t=0;t<TaskCount;++t)if(report.ns[t]||report.calls[t])ring.push(std::string("perf task ")+taskNames[t]+" ns="+std::to_string(report.ns[t])+" max_ns="+std::to_string(report.max[t])+" natives="+std::to_string(report.calls[t]),true);
            };
            while (!stop.load()) {
                Snapshot snap; uint64_t ver;
                { std::lock_guard<std::mutex> lock(mu); snap=shared;workerPrefs=sharedPrefs;ver=cfgVersion;snapChanged.store(false);cfgChanged.store(false);takeSave();
                    reportNow=reportReady;if(reportReady){report=sharedReport;reportReady=false;} }
                if(saveNow)store(workerPrefs.serialize());
                if(reportNow)logReport();
                if(applied!=ver){local=workerPrefs.apply(base);applied=ver;enabled=local.flag("general.bEnabled");autoPrivacy=local.flag("general.bAutoPrivacy",false);normalGap=local.update_ms();appId=local.id();}
                const Config& conf=local;
                auto now = Clock::now();
                if (now >= nextFlush) { flush_log(); nextFlush = now + 10s; }
                if (!enabled) {
                    if (connected) {
                        if(!limiter.allowed(now,4000)){if(!pipe.pump()){drop(nullptr);continue;}wait_config(std::min(limiter.wait(now,4000),500ms));continue;}
                        limiter.mark(now);auto n=nonce();auto d=Clock::now()+300ms;
                        if(pipe.send(1,command(GetCurrentProcessId(),nullptr,n).dump(),d))pipe.await(n,d);
                        drop("VicePresence: actividad desactivada, Discord desconectado");
                    }
                    last = Json(); haveView = false; backoff.reset(); wait_config(500ms); continue;
                }
                if (!connected) {
                    for (int i = 0; i < 10 && !stop.load(); ++i) {
                        if (!pipe.open(i)) continue;
                        auto d = Clock::now() + 2s;
                        if (pipe.send(0, Json({{"v", 1}, {"client_id", appId}}).dump(), d) && pipe.await("", d)) { connected = true; break; }
                        pipe.close();
                    }
                    if (!connected) {
                        auto wait = backoff.next();
                        if (!warned) { warned = true; log(VISE_LOG_WARN, "VicePresence: esperando a Discord (reintento progresivo hasta 60 s)"); }
                        ring.push("Discord no disponible; reintento en " + std::to_string(wait.count()) + " s", true);
                        wait_config(wait); continue;
                    }
                    warned = false; backoff.reset(); discordUp = true; connectedAt = Clock::now();
                    last = Json(); haveView = false;
                    log(VISE_LOG_INFO, "VicePresence: Discord conectado"); ring.push("Discord conectado", true);
                }
                now = Clock::now();
                const int64_t hb = heartbeat.load();
                // Just connected: give the game thread a moment to resume sampling before the first send.
                if ((!hb || hb < ms(connectedAt)) && now - connectedAt < 2s) { wait_any(250ms); continue; }
                Snapshot viewNow=presence_view(snap,hb,ms(now));
                if(autoPrivacy && sampler.hooks.inView) viewNow.background=!sampler.hooks.inView();
                if(hb&&ms(now)-hb>15000&&sampler.hooks.state){uint32_t known=0;auto bits=sampler.hooks.state(&known);auto mode=state_mode(bits,known);if(mode!=Mode::Playing)viewNow.mode=mode;}
                if (!haveView || viewNow != lastView || ver != lastVer) {
                    desired = activity(conf, viewNow, start.load()); // JSON only when the snapshot or the settings changed
                    priority = !haveView || viewNow.mode != sentMode || viewNow.character != sentWho || viewNow.background != sentBackground || viewNow.discreet!=sentDiscreet || ver != sentVer;
                    haveView = true; lastView = viewNow; lastVer = ver;
                    pendingSend = desired != last;
                }
                if (pendingSend) {
                    const int gap = priority ? 4000 : normalGap;
                    if (!limiter.allowed(now, gap)) {
                        if (!pipe.pump()) { drop("VicePresence: Discord perdio conexion"); continue; }
                        wait_any(std::min<std::chrono::milliseconds>(limiter.wait(now, gap), 500ms)); continue;
                    }
                    auto n = nonce(); limiter.mark(now); auto d = Clock::now() + 2s;
                    if (!pipe.send(1, command(GetCurrentProcessId(), desired, n).dump(), d) || !pipe.await(n, d)) {
                        drop("VicePresence: Discord perdio conexion o rechazo la actualizacion"); wait_config(backoff.next()); continue;
                    }
                    if (last.is_null()) log(VISE_LOG_INFO, "VicePresence: Discord confirmo la primera actividad");
                    last = desired; pendingSend = false; acknowledged = true; sentMode = viewNow.mode; sentWho = viewNow.character; sentBackground=viewNow.background;sentDiscreet=viewNow.discreet;sentVer=ver;
                } else if (!pipe.pump()) { drop("VicePresence: Discord perdio conexion"); continue; }
                wait_any(500ms);
            }
            if (connected && limiter.allowed(Clock::now(), 0)) {
                auto d = Clock::now() + 300ms;
                pipe.send(1, command(GetCurrentProcessId(), nullptr, nonce()).dump(), d, true);
            }
            {std::lock_guard<std::mutex> lock(mu);takeSave();workerPrefs=sharedPrefs;}
            if(saveNow)store(workerPrefs.serialize());
            ring.push("VicePresence detenido", true);
            flush_log();
    }
};
static State* state = nullptr;
static std::filesystem::path ini_path() {
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&ini_path), &module)) return L"VicePresence.ini";
    std::wstring path(32768, L'\0'); auto n = GetModuleFileNameW(module, path.data(), DWORD(path.size()));
    if (!n || n >= path.size()) return L"VicePresence.ini";
    path.resize(n);
    auto adjacent = std::filesystem::path(path).parent_path() / L"VicePresence.ini";
    std::error_code ec;
    if (std::filesystem::is_regular_file(adjacent, ec)) return adjacent;
    if (auto vh = GetModuleHandleW(L"ViceHook.dll")) {
        std::wstring folder(32768, L'\0');
        auto len = GetModuleFileNameW(vh, folder.data(), DWORD(folder.size()));
        if (len && len < folder.size()) {
            folder.resize(len); auto file = std::filesystem::path(folder).parent_path() / L"VicePresence.ini";
            if (std::filesystem::is_regular_file(file, ec)) return file;
        }
    }
    // VISE may load the DLL from a temporary hot-reload copy.
    std::wstring exe(32768, L'\0'); auto m = GetModuleFileNameW(nullptr, exe.data(), DWORD(exe.size()));
    if (m && m < exe.size()) {
        exe.resize(m); auto root = std::filesystem::path(exe).parent_path();
        for (const auto& candidate : {root / L"plugins" / L"VicePresence.ini", root / L"mods" / L"VicePresence.ini", root / L"VicePresence.ini"}) {
            ec.clear(); if (std::filesystem::is_regular_file(candidate, ec)) return candidate;
        }
    }
    return adjacent;
}
}
VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info) {
    using namespace vp;
    if (!host || !info) return VISE_ERR_INVALID_ARG;
    if (!native_abi(host)) return VISE_ERR_ABI_MISMATCH;
    if (state) return VISE_ERR_ALREADY_REGISTERED;
    *info = {sizeof(*info), 1, 1, view(kName), view(kVersion), view(kAuthor)};
    try {
        auto path = ini_path(); std::ifstream in(path, std::ios::binary);
        if (!in) { if (host->log) host->log(host->ctx, VISE_LOG_WARN, view("VicePresence: no se encuentra VicePresence.ini junto al ASI")); return VISE_OK; }
        auto c = parse_ini(in);
        if (host->log) for (const auto& w : c.warnings) host->log(host->ctx, VISE_LOG_WARN, view(w));
        if (!c.valid_id()) { if (host->log) host->log(host->ctx, VISE_LOG_WARN, view("VicePresence: Application ID invalido")); return VISE_OK; }
        std::unique_ptr<State> p(new State(host, std::move(c), path));
        p->log(p->menu.available() ? VISE_LOG_INFO : VISE_LOG_WARN, p->menu.available() ? "VicePresence: menu disponible" : "VicePresence: menu no disponible");
        p->log(p->sampler.hooks.label ? VISE_LOG_INFO : VISE_LOG_WARN, p->sampler.hooks.label ? "VicePresence 0.9.1: textLabelGet disponible" : "VicePresence: sin nombres de vehiculos");
        if (p->sampler.hooks.state) p->log(VISE_LOG_INFO, "VicePresence: ViceHook gameState disponible");
        gate.open(p.get());
        auto status = host->register_tick(host->ctx, State::on_tick, p.get(), &p->tick_handle);
        if (status != VISE_OK) { if (!gate.close(2000ms)) p.release(); return status; }
        try { p->worker = std::thread([s = p.get()] { s->run(); }); } catch (...) {
            host->unregister_tick(host->ctx, p->tick_handle);
            if (!gate.close(2000ms)) p.release(); // a tick still inside keeps the state (not freed under it)
            return VISE_ERR_INTERNAL;
        }
        state = p.release(); // from here on the host owns the plugin: always report success
        try { state->note(VISE_LOG_INFO, "VicePresence 0.9.1: inicializado (ABI 1.1+)"); } catch (...) {}
        return VISE_OK;
    } catch (...) { return VISE_ERR_INTERNAL; }
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {
    using namespace vp;
    if (!state) return;
    State* s = state; state = nullptr;
    s->stop.store(true); // a tick already in flight returns at once
    gate.live.store(nullptr);
    s->host->unregister_tick(s->host->ctx, s->tick_handle);
    // vise.h gives no guarantee about ticks after unregister_tick: close the static gate and wait
    // (bounded) for a tick that is already inside. A later tick returns at the gate.
    const bool idle = gate.close(2000ms);
    try { // nothing may escape an extern "C" export
        if (idle) s->menu.close();
        { std::lock_guard<std::mutex> lock(s->mu); } // pairs with the worker's predicate check: no lost wake-up
        s->cv.notify_all(); if (s->worker.joinable()) s->worker.join();
        if(idle&&(s->outQueued||s->saveQueued))s->store((s->outQueued?s->prefs:s->sharedPrefs).serialize()); // a Save from the last ticks
        if (idle) delete s; // otherwise a tick still runs on it: leak it rather than free it under that tick
    } catch (...) {} // a worker that could not be joined is never freed under its feet
}
