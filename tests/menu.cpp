// Simulates the ViceHook overlay exports used by the menu. No game or desktop needed.
#undef NDEBUG // the mock exports below check their arguments with assert, also in -O2 builds (zig defines NDEBUG)
#include "settings.hpp"
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
using BOOL = int;
using HMODULE = void*;
using LPCWSTR = const wchar_t*;
constexpr int VK_BACK = 8, VK_ESCAPE = 27, VK_UP = 38, VK_DOWN = 40, VK_LEFT = 37, VK_RIGHT = 39, VK_RETURN = 13;
constexpr int GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS = 4, GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT = 2;
void GetModuleHandleExW(int, LPCWSTR, HMODULE* p) { *p = (void*)1; }
void* GetProcAddress(HMODULE, const char*) { return nullptr; }
#define VP_MENU_MOCK 1
#include "menu.hpp"
using namespace vp;
static int checks = 0, failures = 0;
#define CHECK(...) do { ++checks; if (!(__VA_ARGS__)) { ++failures; std::cerr << "FAIL " << __LINE__ << ": " << #__VA_ARGS__ << "\n"; } } while (0)
static bool held[256]; static int owner = 0, draws = 0, reads = 0, textures = 0;
static std::string drawn;
static int viewportReads=0,viewportW=1920,viewportH=1080,textMeasurements=0;
int main() {
    std::ifstream f("dist/VicePresence.ini"); CHECK(f.good()); auto base = parse_ini(f);
    auto pref = Preferences::load(base);
    Menu m; m.self = (void*)1;
    m.queryViewport=[](int& w,int& h){++viewportReads;w=viewportW;h=viewportH;return true;};
    m.rect = [](float, float, float, float, uint32_t) { ++draws; };
    m.text = [](const char* s, float, float, float, uint32_t, int) { assert(s && std::strlen(s) > 0); drawn += s; drawn += "\n"; };
    m.down = [](int i) -> int { ++reads; return held[i]; };
    m.top = [](char*, int) { return owner; }; m.isTop = [](int i) -> int { return owner == i; };
    m.pop = [](int i) { assert(i == owner); owner = 0; return 1; };
    m.push = [](HMODULE, const char*, uint32_t mask) { assert(mask == 1); owner = 7; return 7; };
    m.texture = [](const uint32_t* px, int w, int h) { assert(px && w == 956 && h == 208); ++textures; return 5; };
    m.image = [](int, float, float, float, float, float) {};
    bool writable = true; int saves = 0, writes = 0;
    // Same rule as State::save: unchanged preferences are not written.
    auto frame = [&] { m.frame(pref, [&](const Preferences& p) { if (!writable) return false; ++saves; if (p != pref) { ++writes; pref = p; } return true; }); };
    auto tap = [&](int i) { held[i] = true; frame(); frame(); held[i] = false; frame(); };
    // Closed menu: one key read per frame, nothing drawn, no texture.
    draws = reads = 0; for (int i = 0; i < 100; ++i) frame();
    CHECK(reads == 100 && draws == 0 && textures == 0 && viewportReads==0);
    // Another owner holds the input: the menu stays closed.
    owner = 19; tap(116); CHECK(!m.owner); owner = 0;
    m.base = &base;
    m.lastGame.mode = Mode::Playing; m.lastGame.zone = "Key Lento"; m.lastGame.driving = true;
    std::strcpy(m.lastGame.vehicle, "Banshee"); m.lastGame.character = Character::Jason;
    drawn.clear(); tap(116);
    CHECK(m.owner && draws && textures == 1 && m.editor.page == 0 && m.editor.id() == RGeneral);
    CHECK(m.line1 == "Conduciendo por Key Lento" && m.line2 == "Jugando con Jason · Banshee");
    CHECK(viewportReads==1);
    viewportW=3440;viewportH=1440;m.nextViewportCheck={};frame();
    CHECK(m.layout.width==3440&&m.layout.height==1440);
    CHECK(std::abs(m.layout.dx(478)*3440/478-m.layout.dy(104)*1440/104)<.0001f);
    viewportW=viewportH=0;m.nextViewportCheck={};frame();CHECK(m.layout.width==3440);
    viewportW=1920;viewportH=1080;m.nextViewportCheck={};frame();CHECK(m.layout.width==1920);
    m.textWidth=[](const char* text,float h){++textMeasurements;return float(std::strlen(text))*.5f*h*float(viewportH)/float(viewportW);};
    m.nextViewportCheck={};frame();
    CHECK(m.metricsReady&&textMeasurements>0);
    m.nextViewportCheck=Clock::now()+1h;const auto measured=textMeasurements,queried=viewportReads;
    for(int i=0;i<10;++i)frame();
    CHECK(textMeasurements==measured&&viewportReads==queried);
    m.textWidth=nullptr;m.nextViewportCheck={};m.metricsReady=false; // test the normal fallback thereafter
    m.cachedLanguages.fill(0);m.refresh=true;
    CHECK(drawn.find("by b0by1178") != std::string::npos && drawn.find("Configuración") != std::string::npos);
    for (const char* row : {"General", "Presencia de Discord", "Idioma", "Avanzado", "Guardar y cerrar"}) CHECK(drawn.find(row) != std::string::npos);
    // Category pages and their rows.
    auto open = [&](int n) { while (m.editor.page) tap(m.editor.draft.backKey()); while (m.editor.id() != RGeneral) tap(VK_UP); for (int j = 0; j < n - 1; ++j) tap(VK_DOWN); tap(VK_RETURN); CHECK(m.editor.page == n); };
    open(1); drawn.clear(); frame();
    for (const char* row : {"Activar VicePresence", "Modo privacidad", "Mostrar tiempo de juego", "Tecla de apertura"}) CHECK(drawn.find(row) != std::string::npos);
    open(2); drawn.clear(); frame();
    for (const char* row : {"Mostrar personaje", "Mostrar nivel de búsqueda", "Mostrar misión", "Mostrar ubicación", "Mostrar vehículo", "Mostrar dinero total", "Imagen de Discord"})
        CHECK(drawn.find(row) != std::string::npos);
    CHECK(drawn.find("Anterior")!=std::string::npos);
    for(int i=0;i<6;++i)tap(VK_DOWN);
    CHECK(m.editor.id()==RImages);
    tap(VK_RIGHT);CHECK(!m.editor.draft.values[ShowImages]);
    drawn.clear();frame();CHECK(drawn.find("Predeterminada")!=std::string::npos);
    tap(VK_RIGHT);CHECK(m.editor.draft.values[ShowImages]==ImageCustom);
    drawn.clear();frame();CHECK(drawn.find("Personalizada")!=std::string::npos&&drawn.find("Falta URL HTTPS")!=std::string::npos);
    tap(VK_RIGHT);CHECK(m.editor.draft.values[ShowImages]==ImageOriginal); // restore without saving
    drawn.clear();frame();CHECK(drawn.find("Falta URL HTTPS")==std::string::npos);
    open(5);while(m.editor.id()!=RWeatherProvider)tap(VK_DOWN);
    drawn.clear();frame();CHECK(drawn.find("Detectado")!=std::string::npos);
    const auto providerPrefs=m.editor.draft;tap(VK_RETURN);CHECK(m.editor.draft==providerPrefs);
    m.editor.weatherProvider=false;m.refresh=true;drawn.clear();frame();CHECK(drawn.find("No detectado")!=std::string::npos);
    CHECK(!m.editor.available(RExtraWeather));
    m.editor.weatherProvider=true;m.refresh=true;drawn.clear();frame();CHECK(drawn.find("Detectado")!=std::string::npos&&m.editor.available(RExtraWeather));
    open(3); drawn.clear(); frame();
    CHECK(drawn.find("Idioma del menú") != std::string::npos && drawn.find("Idioma de Discord") != std::string::npos && drawn.find("Sincronizado") != std::string::npos);
    open(7); drawn.clear(); frame();
    CHECK(drawn.find("Registro de diagnóstico") != std::string::npos && drawn.find("Medición de rendimiento") != std::string::npos);
    for (const char* gone : {"km/h", "mph", "Velocidad", "Perfil", "retrato", "Saldo", "dinámicas"}) CHECK(drawn.find(gone) == std::string::npos);
    // Backspace from a page goes back, Backspace on the main page cancels without saving.
    tap(VK_BACK); CHECK(m.owner && m.editor.page == 0 && m.editor.id() == RAdvanced);
    tap(VK_BACK); CHECK(!owner && !saves);
    // Save with no change: closes, nothing written.
    tap(116); tap('S'); CHECK(!owner && saves == 1 && writes == 0);
    // Discord language independent from the menu language.
    tap(116); open(3); tap(VK_DOWN); tap(VK_RIGHT); tap(VK_RIGHT);
    CHECK(m.editor.draft.lang() == 0 && m.editor.draft.values[DiscordLang] == 2 && m.line1 == "Driving through Key Lento");
    tap('S'); CHECK(writes == 1 && pref.values[DiscordLang] == 2 && pref.lang() == 0);
    tap(116); open(3); tap(VK_RIGHT); tap(VK_RIGHT); tap(VK_DOWN); tap(VK_LEFT); tap(VK_LEFT);
    CHECK(m.editor.draft.lang() == 2 && m.editor.draft.values[DiscordLang] == 0 && m.line1 == "Dirigindo por Key Lento"); // synced with the menu
    tap(VK_DOWN); tap(VK_DOWN); CHECK(m.editor.id() == RSave);
    writable = false; tap(VK_RETURN); CHECK(m.editor.failed && m.owner && pref.lang() == 0);
    writable = true; tap(VK_RETURN); CHECK(writes == 2 && !owner && pref.lang() == 2);
    // Total money toggle and enable switch.
    tap(116); open(2); for (int i = 0; i < 5; ++i) tap(VK_DOWN); CHECK(m.editor.id() == RMoney); tap(VK_RIGHT); tap('S'); CHECK(pref.values[ShowMoney] == 1);
    tap(116); open(1); tap(VK_RETURN); tap('S'); CHECK(!pref.values[Enabled] && !owner);
    tap(116); open(1); tap(VK_LEFT); tap('S'); CHECK(pref.values[Enabled]);
    tap(116); open(7); tap(VK_RIGHT); tap(VK_DOWN); tap(VK_RIGHT); tap('S'); CHECK(pref.values[Log] && pref.values[Perf]);
    tap(116); tap(116); CHECK(!owner);
    CHECK(textures == 1); // banner created once
    // Key rebinding, conflicts and invalid keys.
    m.hookKey = [](int k) { return k ? 120 : 122; };
    m.claim = [](HMODULE, const char*, const int* k, int, const char*) { return *k; };
    m.conflicts = [](int k, char*, int) { return k == 117 ? 1 : 0; };
    m.release = [](int) {};
    auto keyRowOpen = [&] { tap(116); open(1); tap(VK_DOWN); tap(VK_DOWN); tap(VK_DOWN); CHECK(m.editor.id() == RKey); };
    keyRowOpen(); tap(VK_RETURN); CHECK(m.capture);
    tap(117); CHECK(m.conflict && !m.capture && m.editor.draft.key == 116);
    tap(VK_RETURN); CHECK(m.capture); tap('S'); CHECK(m.invalid && m.capture);
    tap(118); CHECK(!m.capture && m.editor.draft.key == 118);
    tap('S'); CHECK(!owner && pref.key == 118 && m.hotkey == 118);
    tap(118); CHECK(m.owner); tap(118); CHECK(!m.owner);
    // A conflicting key at save time jumps to the key row.
    tap(118); open(1); tap(VK_DOWN); tap(VK_DOWN); tap(VK_DOWN); tap(VK_RETURN); tap(119); m.conflicts = [](int k, char*, int) { return k == 119 ? 1 : 0; };
    tap('S'); CHECK(m.conflict && m.editor.page == keyPage && m.editor.id() == RKey);
    tap(VK_BACK); tap(VK_BACK); CHECK(!owner);
    // Optional extras warn before enabling, mission name is optional.
    m.conflicts=[](int,char*,int){return 0;};
    tap(118);open(5);
    CHECK(!m.editor.draft.values[ExtraSpeed]);
    tap(VK_RIGHT);CHECK(m.editor.confirmExtra&&!m.editor.draft.values[ExtraSpeed]);
    tap(VK_RIGHT);CHECK(!m.editor.confirmExtra&&m.editor.draft.values[ExtraSpeed]);
    while(m.editor.id()!=RExtraMission)tap(VK_DOWN);
    tap(VK_RETURN);CHECK(m.editor.confirmExtra&&!m.editor.draft.values[ExtraMission]);
    tap(VK_RETURN);CHECK(!m.editor.confirmExtra&&m.editor.draft.values[ExtraMission]);
    tap(VK_DOWN);CHECK(m.editor.id()==RExtraActivity&&!m.editor.draft.values[ExtraActivity]);
    tap(VK_RIGHT);CHECK(m.editor.confirmExtra&&!m.editor.draft.values[ExtraActivity]);
    tap(VK_RIGHT);CHECK(!m.editor.confirmExtra&&m.editor.draft.values[ExtraActivity]);
    tap(VK_LEFT);CHECK(!m.editor.draft.values[ExtraActivity]);
    tap(VK_DOWN);CHECK(m.editor.id()==RBack);
    tap(VK_BACK);tap(VK_BACK);CHECK(!owner&&!pref.values[ExtraSpeed]&&!pref.values[ExtraActivity]);
    // Discretion key: zero polling when off, one extra read when enabled, one edge per press.
    reads=0;for(int i=0;i<50;++i)frame();CHECK(reads==50);
    m.setDiscretion(120);CHECK(m.discretionKey==0); // reserved by ViceHook
    m.setDiscretion(117);CHECK(m.discretionKey==117);reads=0;for(int i=0;i<50;++i)frame();CHECK(reads==100);
    held[117]=true;frame();CHECK(m.discretionRequested);m.discretionRequested=false;frame();CHECK(!m.discretionRequested);
    held[117]=false;frame();owner=19;tap(117);CHECK(!m.discretionRequested);owner=0;
    tap(117);CHECK(m.discretionRequested);m.discretionRequested=false;
    m.setDiscretion(0);CHECK(!m.discretionKey);reads=0;for(int i=0;i<50;++i)frame();CHECK(reads==50);
    // Backspace is default. Inactive Esc must not go back, and selecting Esc updates the hint immediately.
    CHECK(pref.backKey()==VK_BACK);
    tap(118);open(1);tap(VK_ESCAPE);CHECK(m.owner&&m.editor.page==1);
    for(int i=0;i<4;++i)tap(VK_DOWN);
    CHECK(m.editor.id()==RBackKey);
    drawn.clear();frame();CHECK(drawn.find("Backspace")!=std::string::npos);
    tap(VK_RIGHT);CHECK(m.editor.draft.backKey()==VK_ESCAPE);
    tap(VK_BACK);CHECK(m.owner&&m.editor.page==1);
    tap(VK_ESCAPE);CHECK(m.owner&&m.editor.page==0);
    tap(VK_ESCAPE);CHECK(!owner&&pref.backKey()==VK_BACK); // cancelled, not saved
    tap(118);open(1);for(int i=0;i<4;++i)tap(VK_DOWN);
    tap(VK_RIGHT);tap('S');CHECK(!owner&&pref.backKey()==VK_ESCAPE);
    tap(118);open(1);tap(VK_BACK);CHECK(m.editor.page==1);
    for(int i=0;i<3;++i){tap(VK_DOWN);}CHECK(m.editor.id()==RKey);
    tap(VK_RETURN);CHECK(m.capture);tap(VK_BACK);CHECK(m.capture);
    tap(VK_ESCAPE);CHECK(!m.capture&&m.editor.page==1);
    tap(VK_DOWN);tap(VK_RIGHT);CHECK(m.editor.draft.backKey()==VK_BACK);
    tap('S');CHECK(!owner&&pref.backKey()==VK_BACK);
    tap(118);open(1);for(int i=0;i<3;++i)tap(VK_DOWN);
    tap(VK_RETURN);CHECK(m.capture);tap(VK_ESCAPE);CHECK(m.capture);
    tap(VK_BACK);CHECK(!m.capture);tap(VK_BACK);CHECK(m.editor.page==0);
    tap(VK_BACK);CHECK(!owner);
    reads=0;for(int i=0;i<50;++i)frame();CHECK(reads==50);
    // The new size and distribution are independent choices and are not extras.
    tap(118);open(1);while(m.editor.id()!=RMenuScale)tap(VK_DOWN);
    tap(VK_RIGHT);CHECK(m.editor.draft.values[MenuScale]==1&&m.layout.option==1&&!m.editor.confirmExtra);
    tap('S');CHECK(pref.values[MenuScale]==1&&!owner);
    tap(118);open(4);while(m.editor.id()!=RDistribution)tap(VK_DOWN);
    tap(VK_RIGHT);CHECK(m.editor.draft.values[Distribution]==0&&!m.editor.confirmExtra);
    tap('S');CHECK(pref.values[Distribution]==0&&!owner);
    // Closed frames do not poll the viewport or measure text.
    const auto closedReads=viewportReads,closedMeasurements=textMeasurements;
    for(int i=0;i<100;++i)frame();
    CHECK(viewportReads==closedReads&&textMeasurements==closedMeasurements);
    // Preview for every combination of options, modes and languages.
    int combos = 0;
    for (int mask = 0; mask < (1 << 9); ++mask)
        for (int lang = 0; lang < LanguageCount; ++lang)
            for (int dl = 0; dl < LanguageCount+1; ++dl)
                for (Mode mode : {Mode::Playing, Mode::Paused, Mode::Dead}) {
                    auto p = pref; p.values[Lang] = lang; p.values[DiscordLang] = dl;
                    int bit = 0; for (int k : {Enabled, Privacy, Elapsed, ShowCharacter, ShowWanted, ShowMission, ShowZone, ShowVehicle, ShowMoney}) p.values[size_t(k)] = (mask >> bit++) & 1;
                    m.editor.begin(p); m.lastGame.mode = mode; m.lastGame.wanted = int8_t(mask % 7); m.lastGame.money = 5000; m.lastGame.mission = int8_t(mask & 1);
                    m.preview(); ++combos;
                    CHECK(!m.line1.empty());
                    if (!p.values[Enabled]) CHECK(m.line1 == disabledText[lang]);
                    if (p.values[Enabled] && p.values[Privacy]) CHECK(m.line2.empty());
                }
    std::cout << "menu combinations: " << combos << "\n";
    std::cout << (failures ? "FAIL " : "PASS ") << checks - failures << "/" << checks << "\n";
    return failures ? 1 : 0;
}
