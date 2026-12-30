// VicePresence 0.10.8 "Personalization & Compatibility Update" by b0by1178.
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
#include "vehicle_fallback.hpp"
#include "menu.hpp"
#include "diag.hpp"
#include "lifecycle.hpp"

namespace vp {
struct Pipe {
    HANDLE h = INVALID_HANDLE_VALUE, event = nullptr; std::atomic_bool& stop;
    std::string receiveBuffer; // reused for replies and unsolicited frames (bounded to 64 KiB)
    explicit Pipe(std::atomic_bool& s) : stop(s) { event = CreateEventW(nullptr, TRUE, FALSE, nullptr); } // reused for every read and write
    ~Pipe() { close(); if (event) CloseHandle(event); }
    void close() { if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); h = INVALID_HANDLE_VALUE; } }
    bool open(int index) {
        close(); wchar_t name[]=L"\\\\.\\pipe\\discord-ipc-0";
        name[sizeof name/sizeof *name-2]=wchar_t(L'0'+index);
        h = CreateFileW(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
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
    bool await(std::string_view nonce, Clock::time_point d, bool stopping = false,bool* rejected=nullptr) {
        if(rejected)*rejected=false;
        auto& body=receiveBuffer;
        while (Clock::now() < d) {
            uint32_t op; if (!receive(op, body, d, stopping)) return false;
            if (op == 2) return false;
            if (op == 3) { if (!send(4, body, d, stopping)) return false; continue; }
            if (op != 1) continue;
            auto j = Json::parse(body, nullptr, false);
            if (!j.is_object()) continue;
            try {
                if (nonce.empty()) { if (ready(j)) return true; if (has_string(j, "evt", "ERROR")) return false; }
                else if (has_string(j, "nonce", nonce)) {
                    if(rejected)*rejected=activity_error(j,nonce);
                    return ack(j, nonce);
                }
            } catch (...) { return false; }
        }
        return false;
    }
    // Idle pipe handling: consume unsolicited events, answer pings, notice a disconnect.
    bool pump() {
        DWORD available = 0; if (!PeekNamedPipe(h, nullptr, 0, nullptr, &available, nullptr)) return false;
        if (!available) return true;
        uint32_t op; auto& body=receiveBuffer; auto d = Clock::now() + 1500ms;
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
    Config base; Options baseOptions; bool missionMemoryAllowed=true;
    Preferences prefs;
    std::filesystem::path settings, logFile;
    Menu menu;
    Sampler sampler;
    LogRing ring;
    // Only the worker accesses this staged batch and the write schedule.
    LogBatch logBatch;
    Clock::time_point nextLogFlush{};
    int logStatus=0; // 0 pending/inactive, 1 confirmed, -1 failed
    std::atomic<int> diagnosticNotice{0};
    PerfWindow perf;
    PhaseWindow phaseStats; KeyTiming keyTiming;
    uint64_t previousReportNs=0; // rollover measured separately in the following report
    HookVersion hookVersion = nullptr;
    // Shared with the worker; guarded by mu.
    std::mutex mu; std::condition_variable cv;
    Preferences sharedPrefs; uint64_t cfgVersion=1;
    // Changed immediately by the game thread on Save/discretion; acknowledged
    // under mu with the new snapshot/preferences. No per-tick increment.
    std::atomic<uint64_t> activityRevision{0};
    uint64_t sharedRevision=0;
    Snapshot shared; int64_t sharedStart=process_start();
    bool saveQueued=false; // user file to write, handed to the worker
    std::atomic_bool cfgChanged{false}, snapChanged{false}, stop{false}, acknowledged{false}, discordUp{false}, saveFailed{false};
    std::atomic<int64_t> heartbeat{0}; // steady ms of the last game tick (every tick), 0 = none yet
    std::thread worker;
    vise_handle_t tick_handle{};
    // Subscriptions are owned by initialization/shutdown; callbacks only
    // coalesce a four-bit hint in a bounded atomic mailbox.
    std::array<vise_handle_t,gameEvents.size()> eventHandles{};
    std::array<bool,gameEvents.size()> eventRegistered{};
    std::atomic<uint32_t> eventInbox{0};
    Clock::time_point eventRefreshAt{};
    using ReadAddonCatalog=int (*)(const char*,char*,int);
    ReadAddonCatalog readAddonCatalog=nullptr;
    std::atomic<uint64_t> addonRequest{0};
    std::mutex addonMu; // never blocking on tick
    uint64_t addonKey=0;Clock::time_point addonRetry{};
    char addonReply[48]{};
    // Game thread only.
    bool started = false, keyChecked = false, zoneSeen = false, pending = false, perfOn = false, suspendDown = true, lastUp = false;
    bool quickPrivacy=false;
    bool weatherProvider=false, weatherChecked=false;
    Clock::time_point weatherRetryAt{};
    int64_t queuedStart=0;
    bool outQueued=false, timerQueued=false; std::atomic_bool persistFailed{false}; // a Save not yet handed to the worker
    Mode loggedMode = Mode::Uncertain;
    const Clock::time_point initAt=Clock::now();
    bool firstTickSeen=false; // game thread
    std::atomic<int64_t> firstTickDelayMs{-1}; // published once by game thread
    bool startupWaitLogged=false, startupTickLogged=false; // worker thread
    Clock::time_point perfStart{}; bool firstPerfWindow=true;
    struct Report { PerfWindow window; uint64_t natives=0,deferred=0,spread=0,hits=0; double seconds=0;
        std::array<uint64_t,TaskCount> ns{},calls{},max{}; uint64_t idle=0,active=0; uint8_t tier=0;
        uint64_t omitted=0; ZoneTiming zone; MissionTitleTiming mission; PhaseWindow phases; uint64_t rolloverNs=0; KeyTiming keys; };
    Report outReport, sharedReport; bool reportPending=false; std::atomic_bool reportReady{false};
    uint64_t missionAddr = 0; int missionState = 0, missionReadLogged=-1; Clock::time_point missionRetry{};

    State(const vise_host_api_v1* h, Config c, const std::filesystem::path& ini)
        : host(h), base(std::move(c)), settings(ini.parent_path() / L"VicePresence.user.ini"), logFile(ini.parent_path() / L"VicePresence.log") {
        std::ifstream saved(settings, std::ios::binary);
        const bool hadFile = saved.good();
        Migration mig;
        prefs = Preferences::load(base, parse_ini(saved), &mig);
        saved.close();
        baseOptions=Options::from(base,false);missionMemoryAllowed=base.flag("general.bMissionMemory");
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
            sampler.hooks.scripts = proc<ReadScripts>(mod, "scriptList");
            // addon-vehicle exists since 0.35.0; never invoke the older
            // full catalogue which might start vicerpf and scan game files.
            if(hookVersion&&hookVersion()>=0x00002300u)
                readAddonCatalog=proc<ReadAddonCatalog>(mod,"catalogGet");
        }
        sampler.hooks.mission = &State::read_mission; sampler.hooks.missionUser = this;
        if(readAddonCatalog){sampler.hooks.vehicleFallback=&State::request_addon_name;sampler.hooks.vehicleUser=this;}
        apply_runtime(Clock::now());
        diag_header(true);
        log(VISE_LOG_INFO,"VicePresence: diagnosticos al inicio (bLog="+std::to_string(prefs.values[Log])+
            ", bPerf="+std::to_string(prefs.values[Perf])+")");
        int stale=0;
        for(auto it=base.v.begin();it!=base.v.end();){
            if(obsolete_key(it->first)){it=base.v.erase(it);++stale;}else ++it;
        }
        if (stale) note(VISE_LOG_INFO, "VicePresence: " + std::to_string(stale) + " claves antiguas de VicePresence.ini se ignoran (ver CHANGELOG.md)");
        if (hadFile && mig.needed()) {
            // Keep a copy of the 0.7.x file once, then rewrite it without the removed options.
            std::error_code ec; auto backup = settings; backup += L".0.7.1.bak";
            if (!std::filesystem::exists(backup, ec)) std::filesystem::copy_file(settings, backup, ec);
            if (ec) note(VISE_LOG_WARN,"VicePresence: no se pudo respaldar el INI; migracion pospuesta");
            else if (write_prefs(prefs.serialize())) note(VISE_LOG_INFO, "VicePresence: VicePresence.user.ini migrado a 0.10.8 (" + std::to_string(mig.obsolete) + " claves obsoletas retiradas)");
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
        ring.push("Discord Application ID: "+base.id()+(base.game_identity()?" | integracion del juego (imagen configurable)":" | aplicacion personalizada"),wait);
        std::string missing;
        if (!sampler.hooks.state) missing += " gameState";
        if (!sampler.hooks.inView) missing += " gameInView";
        if (!sampler.hooks.scripts) missing += " scriptList";
        if (!sampler.hooks.money) missing += " moneyGet";
        if (!sampler.hooks.label) missing += " textLabelGet";
        if (!menu.available()) missing += " menu";
        ring.push(missing.empty() ? "Exportaciones de ViceHook: todas disponibles" : "Exportaciones de ViceHook ausentes:" + missing, wait);
        if(weatherChecked)ring.push(weatherProvider?"DynamicWeatherSeasons: detectado":"DynamicWeatherSeasons: no detectado",wait);
        ring.push("Medicion de rendimiento: " + std::string(perfOn ? "activada" : "desactivada") + " | presupuesto " + std::to_string(sampler.opt.budgetUs) + " us/tick", wait);
    }
    // Settings that the game thread caches as plain values.
    void apply_runtime(Clock::time_point now) {
        auto options=baseOptions; const auto& p=prefs.values;
        options.enabled=p[Enabled]; options.privacy=p[Privacy]||quickPrivacy; options.autoPrivacy=p[AutoPrivacy];
        options.wanted=p[ShowWanted];
        // A base bMission=0 can be enabled by the menu unless the legacy memory switch explicitly forbids it.
        options.mission=p[ShowMission] && !p[Spoiler] && missionMemoryAllowed;
        options.missionName=options.mission&&p[ExtraMission];options.dynamicActivity=p[ExtraActivity];
        options.character=p[ShowCharacter]&&!p[Spoiler];
        options.zone=p[ShowZone];options.zoneDiagnostics=options.zone&&p[Log];options.vehicle=p[ShowVehicle];options.money=p[ShowMoney];
        options.speed=p[ExtraSpeed];options.vehicleType=p[ExtraType];options.driveTime=p[ExtraDrive];
        const bool environment=p[TextStyle]==2||p[EnvironmentAll];
        options.gameClock=environment&&p[ExtraClock];options.weather=weatherProvider&&environment&&p[ExtraWeather];options.weapon=p[ExtraWeapon];
        options.adaptive=p[Adaptive];options.protection=p[Protection];
        options.profile(p[PerformanceMode]);
        sampler.configure(options,p[Perf],now);
        bool was=perfOn; perfOn=p[Perf]; suspendDown=p[Suspend];
        ring.on.store(p[Log]||p[Perf]);
        if(was!=perfOn || perfStart==Clock::time_point{}) {
            perf={};phaseStats={};keyTiming={};previousReportNs=0;perfStart=now;firstPerfWindow=true;
            perf.natives0=sampler.natives;perf.deferred0=sampler.deferred;perf.spread0=sampler.spread;perf.hits0=sampler.cacheHits;
            sampler.taskNs={};sampler.taskCalls={};sampler.taskMaxNs={};sampler.zoneTiming={};sampler.missionTiming={};sampler.idleTicks=sampler.activeTicks=0;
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
    void store(const Preferences& saved) {
        bool ok=false;try{ok=write_prefs(saved.serialize());}catch(...){} persistFailed.store(!ok);
        if(ok) {
            const std::string msg="VicePresence: ajustes guardados (bLog="+std::to_string(saved.values[Log])+
                                  ", bPerf="+std::to_string(saved.values[Perf])+")";
            log(VISE_LOG_INFO,msg);ring.push(msg,true);
        } else saveFailed.store(true);
    }
    // Menu "Save" (game thread): applies the new settings at once and hands the file write to the
    // worker, so the game thread never touches the disk. Unchanged preferences are not written.
    bool save(const Preferences& p) {
        if(p==prefs&&!persistFailed.load())return true;
        auto runtimePrefs=p;
        runtimePrefs.values[MenuScale]=prefs.values[MenuScale];
        runtimePrefs.values[Distribution]=prefs.values[Distribution];
        runtimePrefs.values[ShowImages]=prefs.values[ShowImages]; // presentation only
        const bool runtimeChanged=runtimePrefs!=prefs;
        const bool activityChanged=!p.same_activity(prefs);
        if(runtimeChanged||activityChanged)activityRevision.fetch_add(1); // invalidate unsent Discord data before changing settings
        const bool logWasOn=ring.on.load();
        prefs=p;if(!p.values[DiscretionKey])quickPrivacy=false;
        outQueued=true;
        if(runtimeChanged||activityChanged)pending=true;
        if(runtimeChanged)apply_runtime(Clock::now());
        if(runtimeChanged&&!logWasOn){try{diag_header(false);}catch(...){}} // diagnostic allocation failure must not strand settings
        publish();return true;
    }
    // The game thread hands over plain values only, with no allocation or blocking mutex.
    void publish() {
        if(!pending&&!outQueued&&!timerQueued&&!reportPending)return;
        std::unique_lock<std::mutex> lock(mu,std::try_to_lock);
        if(!lock.owns_lock())return;
        bool notify=false;
        if(pending){
            auto visible=sampler.snap.visible();visible.discreet=quickPrivacy;
            if(visible!=shared){shared=visible;snapChanged.store(true);notify=true;}
            pending=false;
        }
        if(outQueued){sharedPrefs=prefs;++cfgVersion;cfgChanged.store(true);saveQueued=true;outQueued=false;notify=true;}
        const auto revision=activityRevision.load();
        if(sharedRevision!=revision){sharedRevision=revision;snapChanged.store(true);notify=true;}
        // A timer reset is a snapshot event, not a configuration change. Transfer
        // the timestamp under the same mutex as the snapshot and its dirty flag.
        if(timerQueued){
            if(sharedStart!=queuedStart){sharedStart=queuedStart;snapChanged.store(true);notify=true;}
            timerQueued=false;
        }
        if(reportPending){
            if(reportReady.load())outReport.omitted+=sharedReport.omitted+1;
            sharedReport=outReport;reportReady.store(true);reportPending=false;notify=true;
        }
        lock.unlock();if(notify)cv.notify_one();
    }
    // Mission flag of game build 1.0.2.1, read with ReadProcessMemory: no direct dereference,
    // a bad address fails cleanly. The address is resolved once and cached.
    static int read_mission(void* user) { return static_cast<State*>(user)->legacy_mission(); }
    // Report the read result separately from the Discord presentation state;
    // diagnostic messages are opt-in, bounded and contain no memory addresses.
    int mission_result(int result,int reason,const char* diagnostic) {
        if(prefs.values[Log]&&missionReadLogged!=reason){
            missionReadLogged=reason;ring.push(diagnostic,false);
        }
        return result;
    }
    int legacy_mission() {
        if (missionState < 0) return -2;
        if (!missionAddr) {
            auto now = Clock::now();
            if (now < missionRetry) return -1;
            if (!optional_abi(host) || !host->target_image) { missionState = -1; return mission_result(-2,2,"Mision: host sin target_image compatible"); }
            vise_target_image_info_v1 im{}; im.size = sizeof(im);
            constexpr uint64_t rva = 0x09e40e38ULL;
            if (host->target_image(host->ctx, &im) != VISE_OK || !im.base_address) { missionRetry = now + 30s; return mission_result(-1,3,"Mision: imagen del juego no disponible; reintento"); }
            if (im.coff_timestamp != 0x6af783d4u || im.image_size <= rva || im.base_address > UINT64_MAX - rva || !im.build.data ||
                !supported_build({im.build.data, im.build.len}, im.coff_timestamp)) {
                missionState = -1; return mission_result(-2,4,"Mision: version del juego no compatible, deteccion desactivada");
            }
            missionAddr = im.base_address + rva;
        }
        uint8_t b = 0; SIZE_T got = 0;
        if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void*>(missionAddr), &b, 1, &got) || got != 1) {
            missionAddr=0;missionRetry=Clock::now()+30s;
            return mission_result(-1,5,"Mision: lectura no disponible; revalidar imagen tras espera");
        }
        if(b>1)return mission_result(-1,6,"Mision: bandera fuera de 0/1; estado desconocido");
        return mission_result(b,0,"Mision: lectura de bandera valida");
    }
    static bool request_addon_name(void* user,uint64_t model,char* out,size_t cap) {
        auto& s=*static_cast<State*>(user);
        if(!model||!out||cap<sizeof s.addonReply)return false;
        std::unique_lock<std::mutex> lock(s.addonMu,std::try_to_lock);
        if(!lock.owns_lock())return false;
        const auto now=Clock::now();
        if(s.addonKey==model) {
            if(s.addonReply[0]){std::memcpy(out,s.addonReply,sizeof s.addonReply);return true;}
            if(now<s.addonRetry)return false;
        }
        s.addonKey=model;s.addonReply[0]=0;s.addonRetry=now+30s;
        s.addonRequest.store(model,std::memory_order_relaxed);
        return false;
    }
    void resolve_addon_name(uint64_t model) {
        char result[48]{};
        try {
            const int size=readAddonCatalog("addon-vehicle",nullptr,0);
            if(size>0&&size<=addonCatalogLimit&&!stop.load()) {
                std::vector<char> buf(size_t(size)+1,0);
                const int len=readAddonCatalog("addon-vehicle",buf.data(),int(buf.size()));
                if(len>0&&len<=size)addon_name({buf.data(),size_t(len)},model,result);
            }
        }catch(...){} // optional metadata cannot interrupt the Discord session
        std::lock_guard<std::mutex> lock(addonMu);
        if(addonKey==model)std::memcpy(addonReply,result,sizeof addonReply);
    }
    static void VISE_CALL on_event(void* user,vise_str_view_t name,vise_str_view_t) noexcept {
        TickGate::Scope scope(gate,user);
        if(!scope.in||!name.data||name.len>32)return;
        auto& s=*static_cast<State*>(user);
        if(s.stop.load(std::memory_order_relaxed))return;
        const uint32_t hint=event_hint({name.data,name.len});
        if(hint)s.eventInbox.fetch_or(hint,std::memory_order_relaxed);
    }
    void bind_events() noexcept {
        if(!event_abi(host))return;
        for(size_t i=0;i<gameEvents.size();++i) {
            vise_handle_t handle{};
            if(host->subscribe_event(host->ctx,view(gameEvents[i].name),on_event,this,&handle)==VISE_OK) {
                eventHandles[i]=handle;eventRegistered[i]=true;
            }
        }
    }
    void unbind_events() noexcept {
        if(!event_abi(host))return;
        for(size_t i=0;i<eventHandles.size();++i)if(eventRegistered[i]) {
            host->unsubscribe_event(host->ctx,eventHandles[i]);eventRegistered[i]=false;
        }
    }
    // Discovery is read-only. With the menu closed and weather disabled,
    // this runs once; late loads/unloads are retried only on demand.
    void refresh_weather(Clock::time_point now) {
        const bool available=GetModuleHandleW(L"DynamicWeatherSeasons.asi")!=nullptr;
        const bool changed=available!=weatherProvider;
        const bool first=!weatherChecked;
        weatherChecked=true;weatherRetryAt=now+30s;
        weatherProvider=available;menu.editor.weatherProvider=available;
        if(changed&&menu.owner)menu.refresh=true; // refresh only when the existing discovery changes
        if(changed&&prefs.values[ExtraWeather]){
            apply_runtime(now);
            pending=true;
        }
        if(first||changed){
            const char* message=available?"VicePresence: DynamicWeatherSeasons detected (weather experimental)":"VicePresence: DynamicWeatherSeasons absent; weather disabled";
            log(VISE_LOG_INFO,message);ring.push(message,false);
        }
    }
    static void VISE_CALL on_tick(void* user, double) noexcept {
        TickGate::Scope scope(gate, user);
        if (!scope.in) return; // a tick after shutdown or from an old registration: the state may be gone
        auto& s = *static_cast<State*>(user);
        const auto t0 = Clock::now();
        try {
            if (s.stop.load(std::memory_order_relaxed)) return;
            const bool measurePhases=s.perfOn;
            std::array<uint64_t,PhaseCount> phaseNs; // filled only when measurement is on
            auto phaseAt=t0;
            bool menuDuring=measurePhases&&s.menu.owner!=0;
            auto phase=[&](TickPhase which){
                if(!measurePhases)return;
                auto end=Clock::now();
                phaseNs[which]=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(end-phaseAt).count());
                phaseAt=end;
            };
            s.heartbeat.store(ms(t0), std::memory_order_relaxed); // every tick: the game thread is alive
            if(!s.firstTickSeen){
                s.firstTickSeen=true;
                // No one-tick performance window including loading time.
                if(s.perfOn)s.perfStart=t0;
                // Only publish the timestamp here; the worker formats and logs it.
                s.firstTickDelayMs.store(std::chrono::duration_cast<std::chrono::milliseconds>(t0-s.initAt).count(),std::memory_order_relaxed);
            }
            if(!s.weatherChecked||((s.menu.owner||s.prefs.values[ExtraWeather])&&t0>=s.weatherRetryAt))
                s.refresh_weather(t0);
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
            phase(PreludePhase);
            s.menu.confirmed = s.acknowledged.load(std::memory_order_relaxed);
            s.menu.frame(s.prefs,[&](const Preferences& p){return s.save(p);},measurePhases?&s.keyTiming:nullptr);
            if(measurePhases)menuDuring=menuDuring||s.menu.owner!=0;
            phase(MenuPhase);
            if(s.menu.discretionRequested){
                s.menu.discretionRequested=false;
                s.activityRevision.fetch_add(1); // invalidate unsent data even if publish must retry
                s.quickPrivacy=!s.quickPrivacy;s.pending=true;s.apply_runtime(t0);
                if(s.menu.notice)s.menu.notice(s.quickPrivacy?
                    Words{"VicePresence · Discreción activada","VicePresence · Discretion on","VicePresence · Discrição ativa","VicePresence · Discrétion activée","VicePresence · Privatmodus an","VicePresence · Приватность включена","VicePresence · プライバシー有効","VicePresence · Discrezione attiva","VicePresence · Prywatność włączona"}[s.prefs.lang()]:
                    Words{"VicePresence · Discreción desactivada","VicePresence · Discretion off","VicePresence · Discrição inativa","VicePresence · Discrétion désactivée","VicePresence · Privatmodus aus","VicePresence · Приватность выключена","VicePresence · プライバシー無効","VicePresence · Discrezione disattiva","VicePresence · Prywatność wyłączona"}[s.prefs.lang()]);
            }
            if(s.menu.resetRequested){s.menu.resetRequested=false;s.queuedStart=int64_t(std::time(nullptr));s.timerQueued=true;}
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
            // Confirm the actual file write, not just a queued menu setting.
            if((s.perfOn||s.prefs.values[Log])&&s.diagnosticNotice.load(std::memory_order_relaxed)){
                const int result=s.diagnosticNotice.exchange(0);
                if(result&&s.ring.on.load(std::memory_order_relaxed)&&s.menu.notice){
                    static constexpr Words ready={"VicePresence · VicePresence.log activo","VicePresence · VicePresence.log active","VicePresence · VicePresence.log ativo","VicePresence · VicePresence.log actif","VicePresence · VicePresence.log aktiv","VicePresence · VicePresence.log активен","VicePresence · VicePresence.log 有効","VicePresence · VicePresence.log attivo","VicePresence · VicePresence.log aktywny"};
                    static constexpr Words failed={"VicePresence · No se pudo escribir VicePresence.log. Reintentando.","VicePresence · Cannot write VicePresence.log. Retrying.","VicePresence · Falha ao escrever VicePresence.log. Tentando novamente.","VicePresence · Échec du journal. Nouvelle tentative.","VicePresence · Logdatei nicht beschreibbar. Neuer Versuch.","VicePresence · Ошибка записи журнала. Повтор.","VicePresence · ログ書き込み失敗。再試行。","VicePresence · Scrittura log fallita. Nuovo tentativo.","VicePresence · Błąd zapisu logu. Ponawianie."};
                    s.menu.notice((result>0?ready:failed)[s.prefs.lang()]);
                }
            }
            phase(ControlPhase);
            const bool up = s.discordUp.load(std::memory_order_relaxed);
            if(up&&!s.lastUp){if(s.suspendDown){s.sampler.forget_player();s.sampler.snap.mode=Mode::Uncertain;s.pending=true;}s.sampler.schedule(t0);} // Discord is back: refresh everything, spread over ticks
            s.lastUp = up;
            if (should_sample(s.sampler.opt.enabled, up, s.suspendDown)) {
                if(!s.sampler.opt.privacy && s.eventInbox.load(std::memory_order_relaxed) && t0>=s.eventRefreshAt) {
                    const uint32_t flags=s.eventInbox.exchange(0,std::memory_order_relaxed);
                    if(flags) {
                        s.eventRefreshAt=t0+250ms; // coalesce bursts; no event-driven native storm
                        s.sampler.on_events(flags,t0);
                    }
                }
                if (s.sampler.tick(t0)) s.pending = true;
                if (s.sampler.snap.mode != s.loggedMode) {
                    s.loggedMode = s.sampler.snap.mode;
                    if (s.prefs.values[Log]) s.ring.push(modeName(s.loggedMode), false);
                }
                if (!s.zoneSeen && s.sampler.snap.zone && *s.sampler.snap.zone) { s.zoneSeen = true; s.log(VISE_LOG_INFO, "VicePresence: primera zona reconocida (aproximada)"); }
                if (!s.started) { s.started = true; s.log(VISE_LOG_INFO, "VicePresence: primer tick de juego"); }
            }
            phase(SamplePhase);
            if(s.pending&&!s.menu.owner&&s.sampler.snap.mode!=Mode::ModMenu){
                s.menu.lastGame=s.sampler.snap.visible();s.menu.lastGame.discreet=s.quickPrivacy;
            }
            s.publish();
            phase(PublishPhase);
            if (s.perfOn&&measurePhases) { // skip the partially measured activation tick
                const auto measuredEnd=phaseAt;
                s.phaseStats.record(phaseNs,menuDuring,uint64_t(s.sampler.opt.budgetUs)*1000);
                const auto us = std::chrono::duration_cast<std::chrono::microseconds>(measuredEnd - t0).count();
                s.perf.hist.add(uint32_t(std::min<int64_t>(us, UINT32_MAX)));
                if (t0 - s.perfStart >= (s.firstPerfWindow?5s:30s)) {
                    s.firstPerfWindow=false;
                    const uint64_t omitted=s.reportPending?s.outReport.omitted+1:0;
                    s.outReport={s.perf,s.sampler.natives,s.sampler.deferred,s.sampler.spread,s.sampler.cacheHits,
                        std::chrono::duration<double>(t0-s.perfStart).count(),s.sampler.taskNs,s.sampler.taskCalls,s.sampler.taskMaxNs,s.sampler.idleTicks,s.sampler.activeTicks,s.sampler.protection.tier,omitted,s.sampler.zoneTiming,s.sampler.missionTiming,s.phaseStats,s.previousReportNs,s.keyTiming};
                    s.reportPending=true;s.perfStart=t0;s.perf={};s.phaseStats={};s.keyTiming={};s.perf.natives0=s.sampler.natives;s.perf.deferred0=s.sampler.deferred;
                    s.perf.spread0=s.sampler.spread;s.perf.hits0=s.sampler.cacheHits;
                    s.sampler.taskNs={};s.sampler.taskCalls={};s.sampler.taskMaxNs={};s.sampler.zoneTiming={};s.sampler.missionTiming={};s.sampler.idleTicks=s.sampler.activeTicks=0;
                    s.publish();
                    // Rollover and second mailbox publish occur beyond the histogram;
                    // attribute their cost separately in the next report.
                    s.previousReportNs=uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-measuredEnd).count());
                }
            }
        } catch (...) {
            s.menu.close(); s.log(VISE_LOG_WARN, "VicePresence: error de muestreo"); s.ring.push("Error: excepcion en el tick de juego", false);
        }
    }
    template <class Pred> void wait_until(std::chrono::milliseconds delay, Pred pred) {
        std::unique_lock<std::mutex> l(mu); cv.wait_for(l, delay, [&] { return stop.load() || pred(); });
    }
    // Log I/O is independent of the Discord reconnect delay. When logging is
    // off, preserve the original long wait (no periodic diagnostic wakeups).
    void wait_config(std::chrono::milliseconds d) {
        const auto deadline=Clock::now()+d;
        while(!stop.load()&&!cfgChanged.load()){
            auto now=Clock::now();if(now>=deadline)return;
            if(!ring.on.load(std::memory_order_relaxed)&&!logBatch.pending()){
                wait_until(std::chrono::ceil<std::chrono::milliseconds>(deadline-now),[&]{return cfgChanged.load();});
                return;
            }
            drain_report();
            flush_log();
            now=Clock::now();if(now>=deadline)return;
            auto slice=std::min(deadline,now+1s);
            wait_until(std::chrono::ceil<std::chrono::milliseconds>(slice-now),[&]{return cfgChanged.load()||reportReady.load();});
        }
    }
    void wait_any(std::chrono::milliseconds d) { wait_until(d, [&] { return cfgChanged.load() || snapChanged.load() || reportReady.load(); }); }
    void emit_report(Report& report) {
        if(report.omitted)ring.push("perf ventanas omitidas (worker ocupado)="+std::to_string(report.omitted),true);
        ring.push(report.window.summary(report.natives,report.deferred,report.spread,report.hits,report.seconds),true);
        ring.push("perf idle="+std::to_string(report.idle)+" active="+std::to_string(report.active)+" protection="+std::to_string(report.tier),true);
        for(int t=0;t<TaskCount;++t)if(report.ns[t]||report.calls[t])ring.push(std::string("perf task ")+taskNames[t]+" ns="+std::to_string(report.ns[t])+" max_ns="+std::to_string(report.max[t])+(t==MissionTitle?" sdk_calls=":" budget_calls=")+std::to_string(report.calls[t]),true);
        if(report.zone.reads){
            const auto& z=report.zone;
            ring.push("perf zone native_ns="+std::to_string(z.nativeNs)+" native_max_ns="+std::to_string(z.nativeMaxNs)+
                " resolve_ns="+std::to_string(z.resolveNs)+" resolve_max_ns="+std::to_string(z.resolveMaxNs)+
                " reads="+std::to_string(z.reads)+" cooldowns="+std::to_string(z.cooldowns),true);
            const auto& a=z.paths;
            ring.push("perf geo paths invalid="+std::to_string(a[size_t(GeoPath::Invalid)])+" same="+std::to_string(a[size_t(GeoPath::Same)])+
                " certified="+std::to_string(a[size_t(GeoPath::Certified)])+" grid="+std::to_string(a[size_t(GeoPath::Grid)])+
                " outside="+std::to_string(a[size_t(GeoPath::Outside)]),true);
            ring.push("perf geo peak path="+std::to_string(int(z.peak.path))+" candidates="+std::to_string(z.peak.candidates)+
                " alternatives="+std::to_string(z.peak.alternatives),true);
        }
        if(report.mission.reads){
            const auto& m=report.mission;
            ring.push("perf mission sdk_ns="+std::to_string(m.sdkNs)+" sdk_max_ns="+std::to_string(m.sdkMaxNs)+
                " match_ns="+std::to_string(m.matchNs)+" match_max_ns="+std::to_string(m.matchMaxNs),true);
            ring.push("perf mission reads="+std::to_string(m.reads)+" slow="+std::to_string(m.slow)+" invalid="+std::to_string(m.invalid)+
                " baselines="+std::to_string(m.baselines)+" confirmed="+std::to_string(m.confirmed),true);
        }
        if(report.mission.reads||report.mission.noBaseline){
            const auto& a=report.mission.outcomes;
            ring.push("perf mission results no_baseline="+std::to_string(report.mission.noBaseline)+
                " no_reference="+std::to_string(a[size_t(MissionMatch::NoReference)])+
                " no_match="+std::to_string(a[size_t(MissionMatch::NoMatch)])+
                " ambiguous="+std::to_string(a[size_t(MissionMatch::Ambiguous)]),true);
        }
        if(report.keys.reads)ring.push("perf closed_keys reads="+std::to_string(report.keys.reads)+
            " total_ns="+std::to_string(report.keys.ns)+" max_ns="+std::to_string(report.keys.maxNs),true);
        if(report.phases.ticks){
            const auto& f=report.phases;
            ring.push("perf phases ticks="+std::to_string(f.ticks)+" over="+std::to_string(f.overBudget)+
                " menu_ticks="+std::to_string(f.menuTicks)+" rollover_prev_ns="+std::to_string(report.rolloverNs),true);
            auto stage_text=[](const auto& a){
                return " pre="+std::to_string(a[PreludePhase])+" menu="+std::to_string(a[MenuPhase])+
                    " controls="+std::to_string(a[ControlPhase])+" sample="+std::to_string(a[SamplePhase])+
                    " publish="+std::to_string(a[PublishPhase]);
            };
            ring.push("perf phases max_ns"+stage_text(f.max),true);
            ring.push("perf peak ns="+std::to_string(f.peakNs)+stage_text(f.peak)+" menu_open="+std::to_string(f.peakMenu),true);
        }
    }
    void drain_report() {
        if(!reportReady.load())return;
        Report report;
        {
            std::lock_guard<std::mutex> lock(mu);
            if(!reportReady.exchange(false))return;
            report=sharedReport;
        }
        emit_report(report);
    }
    void flush_log(bool force=false) {
        if(!force&&Clock::now()<nextLogFlush)return;
        if(!force&&!ring.on.load(std::memory_order_relaxed)&&!logBatch.pending())return;
        nextLogFlush=Clock::now()+10s;
        bool ok=false, attempted=false;
        const bool retrying=logBatch.pending();
        try {
            logBatch.stage(ring);
            if(!logBatch.pending())return;
            attempted=true;
            ok=logBatch.write([&](std::string_view text){
                std::error_code ec;
                if(std::filesystem::file_size(logFile,ec)>1024*1024&&!ec){
                    auto old=logFile;old.replace_extension(L".old.log");
                    std::filesystem::remove(old,ec);ec.clear();std::filesystem::rename(logFile,old,ec);
                }
                std::ofstream f(logFile,std::ios::binary|std::ios::app);
                f.write(text.data(),static_cast<std::streamsize>(text.size()));f.close();
                return bool(f);
            });
        } catch(...) { attempted=true; }
        if(!attempted)return;
        const int status=ok?1:-1;
        if(logStatus!=status){
            logStatus=status;
            diagnosticNotice.store(status);
            log(ok?VISE_LOG_INFO:VISE_LOG_WARN,ok?"VicePresence: VicePresence.log escritura confirmada":"VicePresence: no se pudo escribir VicePresence.log; reintento en 10 s");
            if(ok)log(VISE_LOG_INFO,"VicePresence: log path: "+logFile.u8string());
        }
        // On failure retain the old batch. The ring stays bounded and reports drops.
        // If diagnostics were disabled while a batch was stuck, drain the last
        // queued records after recovery as well (at most one extra batch).
        if(ok&&retrying&&!ring.on.load(std::memory_order_relaxed))flush_log(true);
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
            Json last, desired; Snapshot lastView; ActivityInput lastInput, sentInput;
            bool haveView = false, pendingRender = false, pendingNumeric = false, connected = false, warned = false;
            Mode sentMode = Mode::Uncertain; Character sentWho = Character::Other; bool sentBackground=false,sentDiscreet=false; uint64_t sentVer=0; int64_t sentStart=0,lastStart=0;
            uint64_t seq = 0, lastVer = 0; Clock::time_point connectedAt{};
            const uint32_t pid=GetCurrentProcessId();const auto noncePrefix=std::to_string(pid)+"-";
            auto nonce = [&] { return noncePrefix + std::to_string(++seq); };
            auto drop = [&](const char* why) {
                connected = false; acknowledged = false; discordUp = false; pipe.close();
                if (why) { log(VISE_LOG_WARN, why); ring.push(why, true); }
            };
            Config local; ActivityFilter filter;uint64_t applied=0,ver=0,renderVer=0,revision=0;
            auto current=[&]{return revision==activityRevision.load()&&!stop.load();};
            Snapshot snap;int64_t timer=0;
            Preferences workerPrefs,renderPrefs; bool saveNow=false, reportNow=false; Report report;
            bool enabled=true,autoPrivacy=false;int normalGap=15000;std::string appId;
            bool diagLog=false,diagPerf=false,haveDiag=false;
            bool externalArtworkRejected=false; // worker only; retained across ordinary reconnects
            Snapshot lastDiag;
            auto takeSave=[&]{saveNow=saveQueued;saveQueued=false;};
            while (!stop.load()) {
                saveNow=reportNow=false;
                // The flags are set while holding mu; consume flagged data under
                // mu. The 500 ms IPC poll needs no lock or snapshot copy if idle.
                if(!applied||cfgChanged.load()||snapChanged.load()||reportReady.load()) {
                    std::lock_guard<std::mutex> lock(mu);
                    const bool snapDirty=snapChanged.exchange(false);
                    cfgChanged.store(false);
                    if(!applied||snapDirty){snap=shared;timer=sharedStart;}
                    ver=cfgVersion;revision=sharedRevision;
                    if(applied!=ver)workerPrefs=sharedPrefs;
                    takeSave();
                    reportNow=reportReady.exchange(false);
                    if(reportNow)report=sharedReport;
                }
                if(saveNow)store(workerPrefs);
                if(reportNow)emit_report(report);
                const bool firstConfig=!applied;
                const bool diagnosticChange=firstConfig||diagLog!=bool(workerPrefs.values[Log])||diagPerf!=bool(workerPrefs.values[Perf]);
                if(applied!=ver){
                    if(!applied||!workerPrefs.same_activity(renderPrefs)){
                        // Toggling the existing image preference is an explicit
                        // user request to retry external artwork, not a timer.
                        if(!applied||workerPrefs.values[ShowImages]!=renderPrefs.values[ShowImages])externalArtworkRejected=false;
                        local=workerPrefs.apply(base);filter=ActivityFilter::from(local);
                        renderPrefs=workerPrefs;++renderVer;haveDiag=false;
                        enabled=local.flag("general.bEnabled");autoPrivacy=filter.autoPrivacy;normalGap=local.update_ms();appId=local.id();
                    }
                    applied=ver;
                }
                if(diagnosticChange){
                    diagLog=workerPrefs.values[Log];diagPerf=workerPrefs.values[Perf];haveDiag=false;
                    if(diagLog||diagPerf){
                        if(logStatus>=0)logStatus=0;
                        ring.push("Diagnosticos activos: bLog="+std::to_string(diagLog)+" bPerf="+std::to_string(diagPerf),true);
                        if(diagPerf)ring.push("perf: primera ventana 5 s; siguientes 30 s; Discord no es necesario para medir ticks",true);
                        flush_log(true);
                    }else if(!firstConfig){
                        flush_log(true); // retain records queued while diagnostics were enabled
                        diagnosticNotice.store(0);
                        if(!logBatch.pending())logStatus=0;
                    }
                }
                const Config& conf=local;
                if(!current()){wait_any(50ms);continue;}
                if(readAddonCatalog&&addonRequest.load(std::memory_order_relaxed)) {
                    const uint64_t model=addonRequest.exchange(0,std::memory_order_relaxed);
                    if(model&&enabled&&filter.vehicle&&!filter.privacy&&!snap.discreet&&
                       !(autoPrivacy&&snap.background)&&!stop.load())resolve_addon_name(model);
                }
                auto now = Clock::now();
                if(!startupTickLogged){
                    const auto delay=firstTickDelayMs.load(std::memory_order_relaxed);
                    if(delay>=0){
                        startupTickLogged=true;
                        char message[128];
                        std::snprintf(message,sizeof message,"VicePresence: primer tick del host tras %lld ms de espera",static_cast<long long>(delay));
                        log(VISE_LOG_INFO,message);ring.push(message,true);
                    }else if(!startupWaitLogged&&heartbeat.load(std::memory_order_relaxed)==0&&now-initAt>=30s){
                        startupWaitLogged=true;
                        const char* message="VicePresence: inicializado, esperando el primer tick del host (carga del juego)";
                        log(VISE_LOG_INFO,message);ring.push(message,true);
                    }
                }
                if(diagLog||diagPerf||logBatch.pending())flush_log();
                if(!current()){wait_any(50ms);continue;}
                // Raw diagnostics are based on the published game snapshot, not a
                // Discord acknowledgement. Do not sample extra natives or bypass privacy.
                if((diagLog||(diagPerf&&filter.weather))&&enabled){
                    auto raw=presence_view(snap,heartbeat.load(),ms(now));
                    if(autoPrivacy&&!filter.privacy&&!raw.discreet&&raw.mode==Mode::Playing&&sampler.hooks.inView)raw.background=!sampler.hooks.inView();
                    auto input=filter.input(raw,timer);
                    if(current()&&!input.snap.discreet&&input.snap.mode==Mode::Playing){
                        if(filter.weather&&(!haveDiag||raw.weatherRaw!=lastDiag.weatherRaw||raw.weather!=lastDiag.weather)){
                            char msg[96];std::snprintf(msg,sizeof msg,"weather raw=0x%llx code=%u",(unsigned long long)raw.weatherRaw,unsigned(raw.weather));ring.push(msg,true);
                        }
                        const char* rawZone=raw.zone?raw.zone:"";
                        if(diagLog){
                            const int rawMission=diagnostic_mission_state(raw);
                            if(filter.mission&&(!haveDiag||rawMission!=lastDiag.mission||input.snap.missionTitle!=lastDiag.missionTitle))
                                ring.push("mission state="+std::to_string(rawMission)+" title="+(input.snap.missionTitle?input.snap.missionTitle:(filter.missionName?"(unconfirmed)":"(disabled)")),true);
                            if(filter.zone&&(!haveDiag||std::string_view(rawZone)!=std::string_view(lastDiag.zone)||raw.zoneReason!=lastDiag.zoneReason))
                                ring.push(std::string("zone=")+rawZone+" reason="+geo_reason_name(raw.zoneReason),true);
                        }
                        lastDiag=input.snap;lastDiag.weatherRaw=raw.weatherRaw;lastDiag.weather=raw.weather;
                        if(diagLog&&filter.mission)lastDiag.mission=int8_t(diagnostic_mission_state(raw));
                        if(diagLog&&filter.zone){lastDiag.zone=rawZone;lastDiag.zoneReason=raw.zoneReason;}
                        haveDiag=true;
                    }else haveDiag=false;
                }
                if (!enabled) {
                    if (connected) {
                        if(!limiter.allowed(now,4000)){if(!pipe.pump()){drop(nullptr);continue;}wait_config(std::min(limiter.wait(now,4000),500ms));continue;}
                        auto n=nonce();auto body=command(pid,nullptr,n).dump();
                        if(!current()){wait_any(50ms);continue;}
                        const auto clearedAt=Clock::now();
                        limiter.mark(clearedAt);auto d=clearedAt+300ms;
                        if(pipe.send(1,body,d))pipe.await(n,d);
                        drop("VicePresence: actividad desactivada, Discord desconectado");
                    }
                    last = Json(); haveView = false; backoff.reset(); wait_config(500ms); continue;
                }
                if (!connected) {
                    for (int i = 0; i < 10 && !stop.load() && !cfgChanged.load(); ++i) {
                        if(diagLog||diagPerf){drain_report();flush_log();}
                        else if(logBatch.pending())flush_log();
                        if (!pipe.open(i)) continue;
                        auto d = Clock::now() + 2s;
                        if (pipe.send(0, Json({{"v", 1}, {"client_id", appId}}).dump(), d) && pipe.await("", d)) { connected = true; break; }
                        pipe.close();
                    }
                    if (!connected) {
                        if(cfgChanged.load())continue;
                        auto wait = backoff.next();
                        if (!warned) { warned = true; log(VISE_LOG_WARN, "VicePresence: esperando a Discord (reintento progresivo hasta 60 s)"); }
                        ring.push("Discord no disponible; reintento en " + std::to_string(wait.count()) + " s", true);
                        wait_config(wait); continue;
                    }
                    warned = false; backoff.reset(); discordUp = true; connectedAt = Clock::now();
                    last = Json(); haveView = false;
                    log(VISE_LOG_INFO, "VicePresence: Discord conectado"); ring.push("Discord conectado", true);
                    if(snapChanged.load()||cfgChanged.load())continue;
                }
                // A slow catalogue, disk write or Discord handshake can span a
                // privacy/save action. Do not render or send the superseded view.
                if(!current()){wait_any(50ms);continue;}
                now = Clock::now();
                const int64_t hb = heartbeat.load();
                // Just connected: give the game thread a moment to resume sampling before the first send.
                if ((!hb || hb < ms(connectedAt)) && now - connectedAt < 2s) { wait_any(250ms); continue; }
                Snapshot viewNow=presence_view(snap,hb,ms(now));
                if(autoPrivacy && sampler.hooks.inView) viewNow.background=!sampler.hooks.inView();
                if(hb&&ms(now)-hb>15000&&sampler.hooks.state){uint32_t known=0;auto bits=sampler.hooks.state(&known);auto mode=state_mode(bits,known);if(mode!=Mode::Playing)viewNow.mode=mode;}
                if (!haveView || viewNow != lastView || timer != lastStart || renderVer != lastVer) {
                    const auto input=filter.input(viewNow,timer);
                    if(!haveView||renderVer!=lastVer||input!=lastInput) {
                        // Coalesce intermediate samples without building JSON until
                        // the next permitted send. Keep only the newest filtered input.
                        pendingRender=last.is_null()||renderVer!=sentVer||input!=sentInput;
                        pendingNumeric=pendingRender&&!last.is_null()&&renderVer==sentVer&&input.numeric_drift(sentInput);
                        if(!pendingRender)desired=Json();
                        lastInput=input;
                    }
                    haveView=true;lastView=viewNow;lastStart=timer;lastVer=renderVer;
                }
                if (pendingRender) {
                    const bool priority=last.is_null()||viewNow.mode!=sentMode||viewNow.character!=sentWho||
                        viewNow.background!=sentBackground||viewNow.discreet!=sentDiscreet||renderVer!=sentVer||lastInput.start!=sentStart;
                    const bool numericOnly=!priority&&pendingNumeric;
                    const int gap = priority ? 4000 : numericOnly ? std::max(normalGap,30000) : normalGap;
                    if (!limiter.allowed(now, gap)) {
                        if (!pipe.pump()) { drop("VicePresence: Discord perdio conexion"); continue; }
                        wait_any(std::min<std::chrono::milliseconds>(limiter.wait(now, gap), 500ms)); continue;
                    }
                    desired=activity(conf,lastInput.snap,lastInput.start,!externalArtworkRejected);
                    if(desired==last){
                        pendingRender=false;desired=Json();
                        if(!pipe.pump())drop("VicePresence: Discord perdio conexion");
                        wait_any(500ms);continue;
                    }
                    auto n = nonce(); auto body=command(pid, desired, n).dump();
                    if(!current()){wait_any(50ms);continue;}
                    // Only automatic privacy needs a fresh focus check at the actual send.
                    if(autoPrivacy&&!filter.privacy&&!viewNow.discreet&&
                        (snapChanged.load()||(sampler.hooks.inView&&viewNow.background!=(!sampler.hooks.inView())))){
                        haveView=false;continue;
                    }
                    // Recheck after serialization/focus query before committing a rate slot.
                    if(!current()){wait_any(50ms);continue;}
                    const auto sendAt=Clock::now();
                    limiter.mark(sendAt);auto d=sendAt+2s;
                    bool rejected=false;
                    if (!pipe.send(1, body, d) || !pipe.await(n, d,false,&rejected)) {
                        // A matching ERROR is different from a disconnected pipe.
                        // Try again without the URL only once per image selection.
                        // Do not send immediately or replay an obsolete snapshot.
                        const auto externalUrl=rejected?conf.external_artwork():std::string_view{};
                        if(rejected&&!externalArtworkRejected&&!externalUrl.empty()&&desired.contains("assets")&&
                           has_string(desired["assets"],"large_image",externalUrl)){
                            externalArtworkRejected=true;++renderVer;haveView=false;
                            log(VISE_LOG_WARN,"VicePresence: Discord rechazo la actividad con imagen externa; se usara la predeterminada");
                            ring.push("Discord: imagen externa rechazada; predeterminada (reactiva la opcion para reintentar)",true);
                            continue; // next attempt uses the same limiter and privacy checks
                        }
                        drop("VicePresence: Discord perdio conexion o rechazo la actualizacion"); wait_config(backoff.next()); continue;
                    }
                    if (last.is_null()) log(VISE_LOG_INFO, "VicePresence: Discord confirmo la primera actividad");
                    if(diagPerf&&current())ring.push(std::string("Discord ACK tipo=")+(priority?"priority":numericOnly?"numeric":"normal")+" intervalo_ms="+std::to_string(gap),true);
                    if(workerPrefs.values[Log]&&current()){
                        for(auto field:{"details","state"})if(desired.contains(field))ring.push(std::string("Discord ")+field+"="+desired[field].get<std::string>(),true);
                        if(desired.contains("assets"))for(auto field:{"large_text","small_text"})if(desired["assets"].contains(field))ring.push(std::string("Discord ")+field+"="+desired["assets"][field].get<std::string>(),true);
                    }
                    last = std::move(desired); pendingRender = false; sentInput=lastInput; acknowledged = true; sentMode = viewNow.mode; sentWho = viewNow.character; sentBackground=viewNow.background;sentDiscreet=viewNow.discreet;sentVer=renderVer;sentStart=lastInput.start;
                } else if (!pipe.pump()) { drop("VicePresence: Discord perdio conexion"); continue; }
                wait_any(500ms);
            }
            if (connected && limiter.allowed(Clock::now(), 0)) {
                auto d = Clock::now() + 300ms;
                pipe.send(1, command(pid, nullptr, nonce()).dump(), d, true);
            }
            {std::lock_guard<std::mutex> lock(mu);takeSave();workerPrefs=sharedPrefs;}
            if(saveNow)store(workerPrefs);
            drain_report();
            ring.push("VicePresence detenido", true);
            flush_log(true);
            if(!logBatch.pending())flush_log(true);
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
        if (!in) { if (host->log) host->log(host->ctx, VISE_LOG_WARN, view("VicePresence: no se encuentra VicePresence.ini junto al ASI")); return VISE_ERR_NOT_FOUND; }
        auto c = parse_ini(in);
        if (host->log) for (const auto& w : c.warnings) host->log(host->ctx, VISE_LOG_WARN, view(w));
        if (!c.valid_id()) { if (host->log) host->log(host->ctx, VISE_LOG_WARN, view("VicePresence: Application ID invalido")); return VISE_ERR_INVALID_ARG; }
        std::unique_ptr<State> p(new State(host, std::move(c), path));
        p->log(VISE_LOG_INFO,"VicePresence: INI activo: "+path.u8string());
        p->log(VISE_LOG_INFO,"VicePresence: Discord Application ID: "+p->base.id()+
            (p->base.game_identity()?" | integracion del juego (imagen configurable)":" | aplicacion personalizada"));
        p->log(p->menu.available() ? VISE_LOG_INFO : VISE_LOG_WARN, p->menu.available() ? "VicePresence: menu disponible" : "VicePresence: menu no disponible");
        p->log(p->sampler.hooks.label ? VISE_LOG_INFO : VISE_LOG_WARN, p->sampler.hooks.label ? "VicePresence 0.10.8: textLabelGet disponible" : "VicePresence: textLabelGet no disponible; se conserva el estado del vehiculo");
        if (p->sampler.hooks.state) p->log(VISE_LOG_INFO, "VicePresence: ViceHook gameState disponible");
        gate.open(p.get());
        auto status = host->register_tick(host->ctx, State::on_tick, p.get(), &p->tick_handle);
        if (status != VISE_OK) {
            if (!gate.close(2000ms)) p.release();
            try { if(host->log)host->log(host->ctx,VISE_LOG_ERROR,view("VicePresence: register_tick fallo ("+std::to_string(status)+")")); }catch(...){}
            return status;
        }
        try { p->worker = std::thread([s = p.get()] { s->run(); }); } catch (...) {
            host->unregister_tick(host->ctx, p->tick_handle);
            if (!gate.close(2000ms)) p.release(); // a tick still inside keeps the state (not freed under it)
            return VISE_ERR_INTERNAL;
        }
        p->bind_events(); // optional; failure preserves periodic polling
        state = p.release(); // from here on the host owns the plugin: always report success
        try { state->note(VISE_LOG_INFO, "VicePresence 0.10.8: inicializado (ABI 1.1+)"); } catch (...) {}
        return VISE_OK;
    } catch (...) { return VISE_ERR_INTERNAL; }
}
VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1*) {
    using namespace vp;
    if (!state) return;
    State* s = state; state = nullptr;
    s->stop.store(true); // a tick already in flight returns at once
    gate.live.store(nullptr);
    s->unbind_events(); // gate closed before unregistering; queued events cannot touch State
    s->host->unregister_tick(s->host->ctx, s->tick_handle);
    // vise.h gives no guarantee about ticks after unregister_tick: close the static gate and wait
    // (bounded) for a tick that is already inside. A later tick returns at the gate.
    const bool idle = gate.close(2000ms);
    try { // nothing may escape an extern "C" export
        if (idle) s->menu.close();
        { std::lock_guard<std::mutex> lock(s->mu); } // pairs with the worker's predicate check: no lost wake-up
        s->cv.notify_all(); if (s->worker.joinable()) s->worker.join();
        if(idle){
            if(s->outQueued||s->saveQueued)
                s->store(s->outQueued?s->prefs:s->sharedPrefs); // a Save from the last ticks
            s->drain_report();
            if(s->reportPending)s->emit_report(s->outReport);
            s->flush_log(true); // worker has joined, no concurrent access to its staging
        }
        if (idle) delete s; // otherwise a tick still runs on it: leak it rather than free it under that tick
    } catch (...) {} // a worker that could not be joined is never freed under its feet
}
