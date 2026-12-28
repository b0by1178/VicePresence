#pragma once
// In-game settings menu (ViceHook overlay). While closed it reads one key per tick (two only with a discretion key);
// nothing is drawn and the banner texture is created on the first opening.
#include "settings.hpp"
#include "header.hpp"
namespace vp {
// GetProcAddress returns a generic FARPROC. Going through void* makes the conversion to the real
// export signature explicit (no -Wcast-function-type-mismatch); the signatures are checked
// against ViceHook 0.35.0 main.h by tests/verify_sdk.py.
template <class F> F proc(HMODULE m, const char* name) { return reinterpret_cast<F>(reinterpret_cast<void*>(GetProcAddress(m, name))); }
struct Menu {
    using Text = void (*)(const char*, float, float, float, uint32_t, int);
    using Rect = void (*)(float, float, float, float, uint32_t);
    using Gradient = void (*)(float, float, float, float, uint32_t, uint32_t, int, float, float);
    using Key = BOOL (*)(int);
    using Push = int (*)(HMODULE, const char*, uint32_t);
    using Top = int (*)(char*, int);
    Text text{}; Rect rect{}; Gradient gradient{}; Key down{}, pop{}, isTop{}; Push push{}; Top top{};
    int (*texture)(const uint32_t*, int, int) = nullptr;
    void (*image)(int, float, float, float, float, float) = nullptr;
    void (*releaseBanner)(int)=nullptr;
    bool resetRequested=false, discretionRequested=false;
    int (*claim)(HMODULE, const char*, const int*, int, const char*) = nullptr;
    void (*release)(int) = nullptr;
    int (*conflicts)(int, char*, int) = nullptr;
    int (*hookKey)(int) = nullptr;
    void (*notice)(const char*) = nullptr;
    HMODULE self{}; int owner = 0, hotkey = 116, claimId = 0, banner = -1, discretionKey=0, discretionClaim=0;
    Editor editor; bool last[256]{}; bool capture = false, conflict = false, invalid = false;
    static inline char moduleAnchor;
    void bind(HMODULE vh, int key, int quick=0) {
#define VP_API(field, name) field = proc<decltype(field)>(vh, name)
        VP_API(text, "drawText"); VP_API(rect, "drawRect"); VP_API(gradient, "drawGradient");
        VP_API(down, "keyIsDown"); VP_API(pop, "inputOwnerPop"); VP_API(push, "inputOwnerPush");
        VP_API(isTop, "inputOwnerIsTop"); VP_API(top, "inputOwnerTop");
        VP_API(texture, "createTextureFromPixels"); VP_API(image, "drawImage"); VP_API(releaseBanner,"releaseTexture");
        VP_API(claim, "inputClaim"); VP_API(release, "inputRelease"); VP_API(conflicts, "inputConflicts");
        VP_API(hookKey, "getHookKey"); VP_API(notice, "showNotification");
#undef VP_API
        GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           reinterpret_cast<LPCWSTR>(&moduleAnchor), &self);
        hotkey = key;
        if (available()) {registerKey();setDiscretion(quick);}
    }
    bool available() const { return self && text && rect && down && pop && push && isTop && top; }
    bool reserved(int vk) const { return hookKey && (hookKey(0) == vk || hookKey(1) == vk); }
    bool busy(int vk) {
        if (reserved(vk)) return true;
        if (!claim || !release || !conflicts) return false;
        int id = vk == hotkey ? claimId : vk==discretionKey ? discretionClaim : claim(self, "VicePresence", &vk, 1, "Menu");
        char msg[256]{}; bool used = id > 0 && conflicts(id, msg, sizeof(msg)) > 0;
        if (id > 0 && id != claimId && id != discretionClaim) release(id);
        return used;
    }
    void registerKey() {
        if (claimId && release) release(claimId);
        claimId = claim && release ? claim(self, "VicePresence", &hotkey, 1, "Menu") : 0;
    }
    void setDiscretion(int vk) {
        if(discretionClaim&&release)release(discretionClaim);
        discretionClaim=0;discretionKey=0;
        if(vk>=112&&vk<=123&&vk!=hotkey&&!busy(vk)){
            discretionKey=vk;
            if(claim&&release)discretionClaim=claim(self,"VicePresence",&discretionKey,1,"Privacy");
            if(down)last[vk]=down(vk)!=0;
        }
    }
    void close() { if (owner) { pop(owner); owner = 0; if(discretionKey&&down)last[discretionKey]=down(discretionKey)!=0; } capture = false; }
    ~Menu() { close(); if(discretionClaim&&release)release(discretionClaim); if (claimId && release) release(claimId); if (banner>=0&&releaseBanner) releaseBanner(banner); }
    static float X(float v) { return (70 + v) / 1920.f; }
    static float Y(float v) { return (106 + v) / 1080.f; }
    void box(float x, float y, float w, float h, uint32_t c, float radius = 0, uint32_t end = 0) {
        if (gradient && (radius != 0.f || end)) gradient(X(x), Y(y), w / 1920, h / 1080, c, end ? end : c, 1, radius / 1080, 0);
        else rect(X(x), Y(y), w / 1920, h / 1080, c);
    }
    void label(const char* s,float x,float y,float size,uint32_t col,int align=0) {
        if(s&&*s)text(s,X(x),Y(y-size*.65f),size/1080,col,align);
    }
    void label(const std::string& s,float x,float y,float size,uint32_t col,int align=0){label(s.c_str(),x,y,size,col,align);}
    Snapshot lastGame;
    const Config* base = nullptr;
    std::string line1, line2;
    bool refresh = true, confirmed = false;
    std::array<std::string,RowCount> cachedValues,cachedLabels,cachedDescriptions;
    Preferences drawnPrefs; bool haveValues=false;
    void values() {
        const auto& p=editor.draft; if(haveValues&&drawnPrefs==p)return;
        drawnPrefs=p;haveValues=true;int l=p.lang();
        for(int i=0;i<RowCount;++i){
            const int k=rowSetting[i]; auto& v=cachedValues[i]; v.clear();
            cachedLabels[i]=fit(labels[i][l],l==6?15:33);
            cachedDescriptions[i]=fit(descriptions[i][l],l==6?30:60);
            if(i>=RGeneral&&i<=RAdvanced)v="›";
            else if(i==RBack)v="‹";else if(i==RSave||i==RResetTime||i==RRestore)v="↵";
            else if(i==RKey)v=Preferences::keyName(p.key);
            else if(i==RBackKey)v=p.backKey()==Preferences::escapeVK?"Escape":"Backspace";
            else if(i==RLang)v=std::string("‹  ")+languages[l]+"  ›";
            else if(i==RDiscordLang)v=std::string("‹  ")+(p.values[DiscordLang]?languages[p.values[DiscordLang]-1]:syncedText[l])+"  ›";
            else if(i==RLocationFormat||i==RCharacterFormat){
                static constexpr Words names[]={styles[0],styles[1],wordExpanded};
                v=names[p.values[k]][l];
            }else if(i==RExtraMission||i==RTemperature)v=unavailableText[l];
            else if(i==RPreciseLocation)v=locationLevels[p.values[k]][l];
            else if(i==RSpeedUnit)v=p.values[k]?"mph":"km/h";
            else if(i==RTextStyle)v=styles[p.values[k]][l];
            else if(i==RPerformanceMode)v=profiles[p.values[k]][l];
            else if(i==RDiscretionKey)v=p.values[k]?Preferences::keyName(p.values[k]):offText[l];
            else if(k>=0)v=p.values[k]?yesText[l]:noText[l];
            v=fit(std::move(v),l==6?10:17);
        }
    }

    static std::string fit(std::string value, int limit) {
        size_t i = 0; int n = 0;
        while (i < value.size()) {
            if ((static_cast<unsigned char>(value[i]) & 0xc0) != 0x80 && ++n > limit) return value.substr(0, i) + "…";
            ++i;
        }
        return value;
    }
    // Discord preview, rebuilt only after a change in the menu.
    void preview() {
        auto& p = editor.draft; int l = p.lang();
        line2.clear();
        if (!p.values[Enabled]) line1 = disabledText[l];
        else {
            auto cfg = p.apply(base ? *base : Config{});
            auto out = activity(cfg, lastGame, 0);
            line1 = fit(out.value("details", ""), l==6?24:35);
            line2 = fit(out.value("state", ""), l==6?30:48);
        }
        refresh = false;
    }
    void draw() {
        auto& p = editor.draft; int l = p.lang();
        if (refresh) preview();
        box(4, 7, 480, 678, 0x08071760, 15); box(0, 0, 478, 678, 0x131222F6, 14);
        if (banner >= 0 && image) image(banner, X(0), Y(0), 478.f / 1920, 104.f / 1080, 1.f);
        else { box(0, 0, 478, 104, 0x582350FF, 12, 0xFB8888FF); label("VICEPRESENCE", 22, 38, 34, 0xFFFFFFFF); }
        label(labels[pageTitle[editor.page]][l], 24, 76, 15, 0xFFF4EDFF);
        values();
        auto& page=pages[editor.page]; const int count=int(page.size())-1;
        const int visible=7, first=std::clamp(editor.row-visible+1,0,std::max(0,count-visible));
        const int step=count>6?36:45;
        auto rowDraw=[&](int i,int y){
            bool sel=editor.id()==i;
            if(sel)box(12,y-step/2+2,454,step-5,0xFF80ACFF,8,0xFFB183FF);
            uint32_t ink=sel?0x23152FFF:i==RSave?0xFF99BAFF:0xF7F4FAFF;
            label(cachedLabels[i],25,y,l>=3?16:19,ink);
            const char* v=i==RKey&&capture?"...":i==RResetTime&&editor.resetTime?"✓":cachedValues[i].c_str();
            label(v,453,y,l>=3?15:18,sel||i==RSave?ink:0x72E8DBFF,2);
        };
        for(int j=first;j<std::min(count,first+visible);++j)rowDraw(page[j],139+(j-first)*step);
        if(count>visible)label(first?"↑":"↓",450,395,15,0x72E8DBFF,2);
        rowDraw(RSave,563);
        box(16, 419, 446, 113, 0x28243EFF, 10);
        label(previewText[l], 30, 442, 14, 0x72E8DBFF);
        if (p.values[Enabled]) label(confirmed?connectedText[l]:pendingText[l], 448, 442, 13, confirmed?0x72E8DBFF:0xFFB183FF, 2);
        label(line1, 30, 473, line1.size() > 30 ? 17 : 20, 0xFFF4FAFF);
        if (!line2.empty()) label(line2, 30, 503, line2.size() > 47 ? 14 : 16, 0xDFDAECFF);
        box(24, 646, 430, 1, 0x39354BFF);
        label("by b0by1178", 239, 661, 15, 0xFF99BAFF, 1);
        box(24, 591, 430, 1, 0x494154FF);
        const char* description=editor.confirmExtra?
            warningText[l]:
            cachedDescriptions[editor.id()].c_str();
        label(description,24,605,14,editor.confirmExtra?0xFFB183FF:0xE2DBEDFF);
        if (editor.failed || conflict || invalid || capture || editor.id() == RKey) {
            const Words msg = editor.failed ? Words{"Error al guardar. Revisa permisos.", "Save failed. Check permissions.", "Erro ao salvar. Verifique as permissões.","Échec de sauvegarde. Vérifiez les droits.","Speichern fehlgeschlagen. Rechte prüfen.","Ошибка сохранения. Проверьте права.","保存失敗。権限を確認。","Salvataggio fallito. Verifica i permessi.","Błąd zapisu. Sprawdź uprawnienia."} :
              conflict ? Words{"Tecla en uso. Selecciona otra.", "Key in use. Select another.", "Tecla em uso. Escolha outra.","Touche utilisée. Choisissez-en une autre.","Taste belegt. Andere wählen.","Клавиша занята. Выберите другую.","使用中のキー。別のキーを選択。","Tasto occupato. Scegline un altro.","Klawisz zajęty. Wybierz inny."} :
              invalid ? Words{"Usa F1–F12, A–Z (excepto S) o 0–9.", "Use F1–F12, A–Z (except S) or 0–9.", "Use F1–F12, A–Z (exceto S) ou 0–9.","F1–F12, A–Z (sauf S) ou 0–9.","F1–F12, A–Z (außer S) oder 0–9.","F1–F12, A–Z (кроме S) или 0–9.","F1–F12、A–Z（S以外）、0–9。","F1–F12, A–Z (tranne S) o 0–9.","F1–F12, A–Z (bez S) lub 0–9."} :
              capture && p.backKey()==Preferences::backspaceVK ? Words{"Pulsa otra tecla · Bksp cancela","Press a new key · Bksp cancels","Outra tecla · Bksp cancela","Nouvelle touche · Bksp annule","Neue Taste · Bksp bricht ab","Нажмите клавишу · Bksp отмена","新しいキー・Bkspで取消","Premi un tasto · Bksp annulla","Naciśnij klawisz · Bksp anuluje"} :
              capture ? Words{"Pulsa la nueva tecla  ·  Esc cancela", "Press a new key  ·  Esc cancels", "Pressione outra tecla  ·  Esc cancela","Nouvelle touche · Échap annule","Neue Taste · Esc bricht ab","Нажмите клавишу · Esc отмена","新しいキー・Escで取消","Premi un tasto · Esc annulla","Naciśnij klawisz · Esc anuluje"} :
              Words{"Enter cambia la tecla  ·  S guarda", "Enter rebinds  ·  S saves", "Enter troca a tecla  ·  S salva","Entrée modifie · S enregistre","Enter ändert · S speichert","Enter меняет · S сохраняет","Enter 変更・S 保存","Invio cambia · S salva","Enter zmienia · S zapisuje"};
            label(msg[l], 24, 629, 14, editor.failed || conflict || invalid ? 0xFF97B7FF : 0xE2DBEDFF);
        } else if(extraRow(editor.id())||editor.id()==RPerformanceMode||editor.id()==RExtras) {
            label(extraWarning[l],24,629,13,0xFFB183FF);
        } else {
            auto hint = [&](int x, int w, const char* k, Words t) { box(x, 617, w, 24, 0x353149FF, 5); label(k, x + w / 2, 629, 15, 0xFAF4FFFF, 1); label(t[l], x + w + 8, 629, 15, 0xD3CDE2FF); };
            hint(25, 47, "↑ ↓", wordMove); hint(156, 48, "← →", wordChange);
            hint(322, 43, p.backKey()==Preferences::escapeVK?"Esc":"Bksp", editor.page ? wordBack : wordCancel);
        }
    }
    bool edge(int k) { bool was = last[k]; last[k] = down(k) != 0; return !was && last[k]; }
    template <class Save> void frame(const Preferences& prefs, Save save) {
        if (!available()) return;
        if (!owner) {
            const bool open=edge(hotkey);
            if(discretionKey&&edge(discretionKey)&&!open){
                char current[128]{}; if(!top(current,sizeof current))discretionRequested=true;
            }
            if(!open)return; // unassigned discretion: exactly one key read, no drawing
            char current[128]{}; if (top(current, sizeof(current))) return;
            owner = push(self, "VicePresence", 1u); if (!owner) return;
            if (banner == -1 && texture && image) { banner = texture(viceHeader, 956, 208); if (banner < 0) banner = -2; }
            editor.begin(prefs); refresh = true; invalid = false; conflict = busy(hotkey);
            for (int k : {hotkey,editor.draft.backKey(),VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,VK_RETURN,int('S')}) last[k]=down(k)!=0;
        } else {
            if (!isTop(owner)) return;
            if (capture) {
                int hit = 0; for (int k = 8; k <= 165; k++) if (edge(k) && !hit) hit = k;
                if (hit) {
                    conflict = invalid = false;
                    if (hit == editor.draft.backKey()) capture = false;
                    else if (hit==Preferences::backspaceVK||hit==Preferences::escapeVK) {} // inactive back key does not cancel
                    else if (!Preferences::bindable(hit)||hit==editor.draft.values[DiscretionKey]) invalid = true;
                    else if (hit != hotkey && busy(hit)) { conflict = true; capture = false; }
                    else { editor.draft.key = hit; capture = false; }
                }
                draw(); return;
            }
            bool toggle = edge(hotkey), back = edge(editor.draft.backKey()), up = edge(VK_UP), dn = edge(VK_DOWN);
            bool left = edge(VK_LEFT), right = edge(VK_RIGHT), enter = edge(VK_RETURN), commit = edge('S');
            if (toggle || (back && !editor.page)) { close(); return; }
            if (back) { editor.back(); conflict = invalid = false; draw(); return; }
            const auto before=editor.draft;
            if (up || dn) { editor.move(up ? -1 : 1); conflict = invalid = false; }
            else if (commit || (enter && editor.id() == RSave)) {
                int key = editor.draft.key, quick=editor.draft.values[DiscretionKey];
                if(quick&&(quick==key||busy(quick))){conflict=true;editor.page=keyPage;editor.row=discretionRow;}
                else if (key != hotkey && busy(key)) { conflict = true; editor.page = keyPage; editor.row = keyRow; }
                else if (save(editor.draft)) {
                    if (key != hotkey) { hotkey = key; registerKey(); }
                    if(quick!=discretionKey)setDiscretion(quick);
                    resetRequested=editor.resetTime; last[hotkey] = down(hotkey) != 0; close(); return;
                } else editor.failed = true;
            } else if (editor.id() == RKey && (enter || left || right)) {
                conflict = invalid = editor.failed = false; capture = true;
                for (int k = 8; k <= 165; k++) last[k] = down(k) != 0;
            } else if (left || right || enter) editor.change(left ? -1 : 1);
            if(editor.draft.backKey()!=before.backKey())last[editor.draft.backKey()]=down(editor.draft.backKey())!=0;
            if(editor.draft!=before)refresh=true;
        }
        draw();
    }
};
}
