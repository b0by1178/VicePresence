#pragma once
// In-game settings menu (ViceHook overlay). While closed it reads one key per tick (two only with a discretion key);
// nothing is drawn and the banner texture is created on the first opening.
#include "settings.hpp"
#include "header.hpp"
#include "menu_layout.hpp"
#include "diag.hpp"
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
    Text text{}; Rect rect{}; Gradient gradient{};
    float (*textWidth)(const char*,float)=nullptr;
    bool (*queryViewport)(int&,int&)=nullptr;
    MenuLayout layout; Clock::time_point nextViewportCheck{};
    bool previewLayoutDirty=true,metricsReady=false,previewCompact=false; Key down{}, pop{}, isTop{}; Push push{}; Top top{};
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
        VP_API(textWidth,"getTextWidth");
#if defined(_WIN32) && !defined(VP_MENU_MOCK)
        queryViewport=&window_size;
#endif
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
#if defined(_WIN32) && !defined(VP_MENU_MOCK)
    // No enumeration, hooks, render callback or extra imports. Resolve the
    // already loaded system DLL only when the menu first requests its viewport.
    static bool window_size(int& w,int& h) noexcept {
        using Foreground=decltype(&::GetForegroundWindow);
        using WindowPid=decltype(&::GetWindowThreadProcessId);
        using ClientRect=decltype(&::GetClientRect);
        static const HMODULE user32=GetModuleHandleW(L"user32.dll");
        static const auto foreground=user32?proc<Foreground>(user32,"GetForegroundWindow"):nullptr;
        static const auto windowPid=user32?proc<WindowPid>(user32,"GetWindowThreadProcessId"):nullptr;
        static const auto clientRect=user32?proc<ClientRect>(user32,"GetClientRect"):nullptr;
        if(!foreground||!windowPid||!clientRect)return false;
        const HWND hwnd=foreground();DWORD pid=0;RECT area{};
        if(!hwnd||!windowPid(hwnd,&pid)||pid!=GetCurrentProcessId()||
           !clientRect(hwnd,&area))return false;
        const long width=area.right-area.left,height=area.bottom-area.top;
        if(width<320||height<200||width>32768||height>32768)return false;
        w=int(width);h=int(height);return true;
    }
#endif
    void update_layout(Clock::time_point now) {
        int w=layout.width,h=layout.height;bool sampled=false;
        if(now>=nextViewportCheck){
            sampled=true;
            nextViewportCheck=now+1s;
            int candidateW=w,candidateH=h;
            if(queryViewport&&queryViewport(candidateW,candidateH)&&MenuLayout::valid(candidateW,candidateH)){
                w=candidateW;h=candidateH;
            }
        }
        const bool changed=layout.update(w,h,editor.draft.values[MenuScale]);
        bool metricChange=false;
        if(sampled&&textWidth){const float measured=textWidth("M",layout.dy(16));const bool ready=std::isfinite(measured)&&measured>0;metricChange=ready!=metricsReady;metricsReady=ready;}
        if(changed||metricChange){
            cachedLanguages.fill(0);previewLayoutDirty=true;refresh=true;
            staticTextCache={};
        }
    }
    float X(float v)const{return layout.x(v);}
    float Y(float v)const{return layout.y(v);}
    void box(float x, float y, float w, float h, uint32_t c, float radius = 0, uint32_t end = 0) {
        if (gradient && (radius != 0.f || end)) gradient(X(x), Y(y), layout.dx(w), layout.dy(h), c, end ? end : c, 1, layout.dy(radius), 0);
        else rect(X(x), Y(y), layout.dx(w), layout.dy(h), c);
    }
    void label(const char* s,float x,float y,float size,uint32_t col,int align=0) {
        if(s&&*s)text(s,X(x),Y(y-size*.65f),layout.dy(size),col,align);
    }
    void label(const std::string& s,float x,float y,float size,uint32_t col,int align=0){label(s.c_str(),x,y,size,col,align);}
    // Measure using the host's real glyph metrics if available. The fallback
    // uses conservative per-codepoint widths, not raw UTF-8 byte counts.
    bool fits_width(const std::string& value,float size,float maxw)const {
        if(value.empty())return true;
        if(textWidth){
            const float width=textWidth(value.c_str(),layout.dy(size));
            if(std::isfinite(width)&&width>0)return width<=layout.dx(maxw);
        }
        float units=0;
        for(unsigned char c:value)if((c&0xc0)!=0x80)units+=c<0x80?.56f:c<0xe0?.70f:1.05f;
        return units*size<=maxw;
    }
    std::string fit_width(std::string_view value,float size,float maxw)const {
        auto full=shorten(value,256);
        if(fits_width(full,size,maxw))return full;
        // Binary search the longest valid prefix. shorten never splits UTF-8.
        size_t lo=0,hi=full.size();
        while(lo<hi){
            const size_t mid=(lo+hi+1)/2;
            if(fits_width(shorten(full,mid)+"…",size,maxw))lo=mid;else hi=mid-1;
        }
        return fits_width("…",size,maxw)?shorten(full,lo)+"…":std::string{};
    }
    struct StaticText { std::string input,output;float size=0,width=0; };
    std::array<StaticText,8> staticTextCache{};
    const std::string& static_text(size_t id,const char* raw,float size,float width){
        auto& t=staticTextCache[id];
        if(t.input!=raw||t.size!=size||t.width!=width){
            t.input=raw;t.output=fit_width(t.input,size,width);t.size=size;t.width=width;
        }
        return t.output;
    }
    Snapshot lastGame;
    const Config* base = nullptr;
    std::string line1, line2, line3;
    std::array<std::string,5> previewLines{};
    std::array<float,5> previewSizes{};
    bool refresh = true, confirmed = false;
    std::array<std::string,RowCount> cachedValues,cachedLabels,cachedDescriptions;
    Preferences previewPrefs; Snapshot previewGame;
    bool havePreview=false;
    std::array<int,RowCount> cachedLanguages{},cachedRowValues{}; // language+1; zero = never built
    int lastDrawPage=-1,lastDrawFirst=-1;
    void value(int i,int l) {
        const auto& p=editor.draft;
        const int k=rowSetting[i];
        const int key=i==RWeatherProvider?int(editor.weatherProvider):i==RKey?p.key:k>=0?p.values[k]:0;
        const bool languageChanged=cachedLanguages[i]!=l+1;
        if(!languageChanged&&cachedRowValues[i]==key)return;
        if(languageChanged){
            cachedLabels[i]=fit_width(labels[i][l],l>=3?16:19,270);
            cachedDescriptions[i]=descriptions[i][l];
        }else if(i==RImages)cachedDescriptions[i]=descriptions[i][l]; // reset a stale URL hint
        auto& v=cachedValues[i];v.clear();
        if(i>=RGeneral&&i<=RAdvanced)v="›";
        else if(i==RBack)v="‹";else if(i==RSave||i==RResetTime||i==RRestore)v="↵";
        else if(i==RKey)v=Preferences::keyName(p.key);
        else if(i==RBackKey)v=p.backKey()==Preferences::escapeVK?"Escape":"Backspace";
        else if(i==RLang||i==RDiscordLang){
            const char* name=i==RLang?languages[l]:(p.values[DiscordLang]?languages[p.values[DiscordLang]-1]:syncedText[l]);
            v=std::string("‹  ")+name+"  ›";
            // Decorative arrows must not shorten the actual language choice.
            if(!fits_width(v,l>=3?15:18,146))v=name;
        }
        else if(i==RLocationFormat||i==RCharacterFormat){
            static constexpr Words names[]={styles[0],styles[1],wordExpanded};
            v=names[p.values[k]][l];
        }else if(i==RPreciseLocation)v=locationLevels[p.values[k]][l];
        else if(i==RSpeedUnit)v=p.values[k]?"mph":"km/h";
        else if(i==RClockFormat)v=p.values[k]?"12 h":"24 h";
        else if(i==RTextStyle)v=styles[p.values[k]][l];
        else if(i==RDistribution){v=distributions[p.values[k]][l];cachedDescriptions[i]=distributionDescriptions[p.values[k]][l];}
        else if(i==RMenuScale){static constexpr const char* sizes[]={"","80%","100%","120%","140%"};v=p.values[k]?sizes[p.values[k]]:autoMenuScale[l];}
        else if(i==RPerformanceMode)v=profiles[p.values[k]][l];
        else if(i==RDiscretionKey)v=p.values[k]?Preferences::keyName(p.values[k]):offText[l];
        else if(i==RImages){
            static constexpr Words previous={"Anterior","Previous","Anterior","Précédente","Vorheriges","Прежнее","従来のロゴ","Precedente","Poprzedni"};
            static constexpr Words custom={"Original","Original","Original","Original","Original","Исходное","元の画像","Originale","Oryginalny"};
            static constexpr Words automatic={"Predeterminada","Default","Padrão","Par défaut","Standard","Стандартное","既定","Predefinita","Domyślny"};
            static constexpr Words fromUrl={"Personalizada","Custom URL","Personalizada","Personnalisée","Eigene URL","Своя URL","カスタムURL","Personalizzata","Własny URL"};
            static constexpr Words urlReady={"URL del INI. Reinicia si la cambias.","INI URL. Restart if changed.","URL do INI. Reinicie se alterar.","URL INI. Redémarrez après modification.","INI-URL. Nach Änderung neu starten.","URL из INI. Перезапуск после смены.","INIのURL。変更後は再起動。","URL INI. Riavvia dopo modifica.","URL z INI. Uruchom ponownie po zmianie."};
            static constexpr Words urlMissing={"Falta URL HTTPS válida en el INI.","Valid HTTPS URL missing in INI.","Falta URL HTTPS válida no INI.","URL HTTPS valide manquante dans INI.","Gültige HTTPS-URL fehlt in INI.","В INI нет допустимого HTTPS URL.","INIに有効なHTTPS URLがありません。","Manca un URL HTTPS valido in INI.","Brak poprawnego URL HTTPS w INI."};
            if(p.values[k]==ImageCustom){v=fromUrl[l];cachedDescriptions[i]=(base&&!base->custom_image_url().empty()?urlReady:urlMissing)[l];}
            else v=p.values[k]==ImageOriginal?(base&&base->game_identity()?previous[l]:custom[l]):automatic[l];
        }else if(i==RWeatherProvider){
            static constexpr Words detected={"Detectado","Detected","Detectado","Détecté","Erkannt","Обнаружен","検出済み","Rilevato","Wykryto"};
            static constexpr Words missing={"No detectado","Not detected","Não detectado","Non détecté","Nicht erkannt","Не обнаружен","未検出","Non rilevato","Nie wykryto"};
            v=(editor.weatherProvider?detected:missing)[l];
        }
        else if(k>=0)v=p.values[k]?yesText[l]:noText[l];
        v=fit_width(v,l>=3?15:18,146);
        cachedLanguages[i]=l+1;cachedRowValues[i]=key;
    }
    // Only the seven visible rows and Save need strings. A navigation-only
    // frame does not rebuild preview/config or text of hidden pages.
    void values(int first,int count,int l) {
        const auto& page=pages[editor.page];
        for(int j=first;j<std::min(count,first+7);++j)value(page[j],l);
        value(RSave,l);
        lastDrawPage=editor.page;lastDrawFirst=first;
    }

    void preview_wrap() {
        previewLines={};previewSizes={};size_t at=0;
        // Keep the old spacious two-line preview whenever its text fits.
        previewCompact=line3.empty()&&fits_width(line1,20,416)&&fits_width(line2,16,416);
        if(previewCompact){
            previewLines[0]=line1;previewSizes[0]=20;previewLines[1]=line2;previewSizes[1]=16;
            previewLayoutDirty=false;return;
        }
        auto pushLine=[&](std::string text,float size){previewSizes[at]=size;previewLines[at++]=std::move(text);};
        auto add=[&](std::string_view value,int maxLines,float size){
            while(!value.empty()&&maxLines--&&at<previewLines.size()){
                auto full=std::string(value);
                if(fits_width(full,size,416)){pushLine(std::move(full),size);break;}
                if(!maxLines){pushLine(fit_width(value,size,416),size);break;}
                // One bounded binary search, then choose the last word
                // boundary in the fitting prefix. No per-word SDK measurements.
                auto clipped=fit_width(value,size,416);
                if(clipped.size()<=3||clipped.compare(clipped.size()-3,3,"…")!=0){pushLine(std::move(clipped),size);break;}
                clipped.resize(clipped.size()-3); // final ellipsis
                const size_t split=clipped.rfind(' ');
                if(split==std::string_view::npos||split==0){
                    const auto consumed=clipped.size();
                    pushLine(std::move(clipped),size);value.remove_prefix(consumed);continue;
                }
                pushLine(clipped.substr(0,split),size);
                value.remove_prefix(split+1);
                while(!value.empty()&&value.front()==' ')value.remove_prefix(1);
            }
        };
        add(line1,2,15);add(line2,2,15);
        if(!line3.empty())add(std::string(hoverPreview[editor.draft.lang()])+": "+line3,1,13);
        previewLayoutDirty=false;
    }
    // Discord preview, rebuilt only after a change in the menu.
    void preview() {
        auto& p = editor.draft; int l = p.lang();
        if(havePreview&&p.same_activity(previewPrefs)&&lastGame==previewGame){refresh=false;return;}
        line2.clear();line3.clear();
        if (!p.values[Enabled]) line1 = disabledText[l];
        else {
            static const Config emptyBase;
            auto cfg = p.apply(base ? *base : emptyBase); // avoid copying a temporary base map
            auto out=activity_text(cfg,lastGame);
            line1=fit_presence(out.details);
            line2=fit_presence(out.state);
            auto hover=out.largeExtra; if(!out.smallExtra.empty()){if(!hover.empty())hover+=" · ";hover+=out.smallExtra;}
            if(!hover.empty())line3=shorten(hover,256);
        }
        previewPrefs=p;previewGame=lastGame;havePreview=true;refresh=false;previewLayoutDirty=true;
    }
    void draw() {
        update_layout(Clock::now());
        const auto& p = editor.draft; const int l = p.lang();
        const auto& page=pages[editor.page]; const int count=int(page.size())-1;
        const int visible=7, first=std::clamp(editor.row-visible+1,0,std::max(0,count-visible));
        const int selected=editor.id();
        if(refresh||lastDrawPage!=editor.page||lastDrawFirst!=first)values(first,count,l);
        if(refresh)preview();
        if(previewLayoutDirty)preview_wrap();
        box(4, 7, 480, 678, 0x08071760, 15); box(0, 0, 478, 678, 0x131222F6, 14);
        if (banner >= 0 && image) image(banner, X(0), Y(0), layout.dx(478), layout.dy(104), 1.f);
        else { box(0, 0, 478, 104, 0x582350FF, 12, 0xFB8888FF); label("VICEPRESENCE", 22, 38, 34, 0xFFFFFFFF); }
        const char* heading=labels[pageTitle[editor.page]][l];
        if(editor.page==5){
            static constexpr Words vehicleGroup={"Extras · Vehículo","Extras · Vehicle","Extras · Veículo","Extras · Véhicule","Extras · Fahrzeug","Дополнительно · Транспорт","追加機能・車両","Extra · Veicolo","Dodatki · Pojazd"};
            static constexpr Words envGroup={"Extras · Entorno","Extras · Environment","Extras · Ambiente","Extras · Environnement","Extras · Umgebung","Дополнительно · Среда","追加機能・環境","Extra · Ambiente","Dodatki · Otoczenie"};
            static constexpr Words progressGroup={"Extras · Personaje y progreso","Extras · Character and progress","Extras · Personagem e progresso","Extras · Personnage et progression","Extras · Figur und Fortschritt","Дополнительно · Персонаж","追加機能・キャラと進行","Extra · Personaggio e progressi","Dodatki · Postać i postęp"};
            if(editor.row<4)heading=vehicleGroup[l];else if(editor.row<10)heading=envGroup[l];else if(editor.row<13)heading=progressGroup[l];
        }
        label(static_text(0,heading,15,430), 24, 76, 15, 0xFFF4EDFF);
        const int step=count>6?36:45;
        auto rowDraw=[&](int i,int y){
            bool sel=selected==i;
            if(sel)box(12,y-step/2+2,454,step-5,0xFF80ACFF,8,0xFFB183FF);
            uint32_t ink=sel?0x23152FFF:!editor.available(i)?0x9D96A9FF:i==RSave?0xFF99BAFF:0xF7F4FAFF;
            label(cachedLabels[i],25,y,l>=3?16:19,ink);
            const char* v=i==RKey&&capture?"...":i==RResetTime&&editor.resetTime?"✓":cachedValues[i].c_str();
            label(v,453,y,l>=3?15:18,sel||i==RSave?ink:i==RWeatherProvider&&!editor.weatherProvider?0xFFB183FF:0x72E8DBFF,2);
        };
        for(int j=first;j<std::min(count,first+visible);++j)rowDraw(page[j],139+(j-first)*step);
        if(count>visible)label(first?"↑":"↓",450,395,15,0x72E8DBFF,2);
        rowDraw(RSave,563);
        box(16, 419, 446, 113, 0x28243EFF, 10);
        label(previewText[l], 30, 442, 14, 0x72E8DBFF);
        if (p.values[Enabled]) label(confirmed?connectedText[l]:pendingText[l], 448, 442, 13, confirmed?0x72E8DBFF:0xFFB183FF, 2);
        for(size_t i=0;i<previewLines.size();++i)if(!previewLines[i].empty())
            label(previewLines[i],30,previewCompact?473+float(i)*30:459+float(i)*16,previewSizes[i],i==0?0xFFF4FAFF:previewSizes[i]<15?0xC2C0D0FF:0xDFDAECFF);
        box(24, 646, 430, 1, 0x39354BFF);
        label("by b0by1178", 239, 661, 15, 0xFF99BAFF, 1);
        box(24, 591, 430, 1, 0x494154FF);
        static constexpr Words unavailable={"Activa primero la opción principal.","Enable the related option first.","Ative primeiro a opção principal.","Activez d’abord l’option liée.","Zuerst die Hauptoption aktivieren.","Сначала включите основную опцию.","先に関連する設定を有効化。","Attiva prima l’opzione principale.","Najpierw włącz główną opcję."};
        static constexpr Words weatherMissing={"Instala Dynamic Weather & Seasons.","Install Dynamic Weather & Seasons.","Instale Dynamic Weather & Seasons.","Installez Dynamic Weather & Seasons.","Dynamic Weather & Seasons installieren.","Установите Dynamic Weather & Seasons.","Dynamic Weather & Seasons を導入。","Installa Dynamic Weather & Seasons.","Zainstaluj Dynamic Weather & Seasons."};
        const char* description=(selected==RExtraWeather||selected==RWeatherProvider)&&!editor.weatherProvider?weatherMissing[l]:!editor.available(selected)?unavailable[l]:editor.confirmExtra?
            warningText[l]:
            cachedDescriptions[selected].c_str();
        label(static_text(1,description,14,430),24,605,14,editor.confirmExtra?0xFFB183FF:0xE2DBEDFF);
        if (editor.failed || conflict || invalid || capture || selected == RKey) {
            const Words msg = editor.failed ? Words{"Error al guardar. Revisa permisos.", "Save failed. Check permissions.", "Erro ao salvar. Verifique as permissões.","Échec de sauvegarde. Vérifiez les droits.","Speichern fehlgeschlagen. Rechte prüfen.","Ошибка сохранения. Проверьте права.","保存失敗。権限を確認。","Salvataggio fallito. Verifica i permessi.","Błąd zapisu. Sprawdź uprawnienia."} :
              conflict ? Words{"Tecla en uso. Selecciona otra.", "Key in use. Select another.", "Tecla em uso. Escolha outra.","Touche utilisée. Choisissez-en une autre.","Taste belegt. Andere wählen.","Клавиша занята. Выберите другую.","使用中のキー。別のキーを選択。","Tasto occupato. Scegline un altro.","Klawisz zajęty. Wybierz inny."} :
              invalid ? Words{"Usa F1–F12, A–Z (excepto S) o 0–9.", "Use F1–F12, A–Z (except S) or 0–9.", "Use F1–F12, A–Z (exceto S) ou 0–9.","F1–F12, A–Z (sauf S) ou 0–9.","F1–F12, A–Z (außer S) oder 0–9.","F1–F12, A–Z (кроме S) или 0–9.","F1–F12、A–Z（S以外）、0–9。","F1–F12, A–Z (tranne S) o 0–9.","F1–F12, A–Z (bez S) lub 0–9."} :
              capture && p.backKey()==Preferences::backspaceVK ? Words{"Pulsa otra tecla · Bksp cancela","Press a new key · Bksp cancels","Outra tecla · Bksp cancela","Nouvelle touche · Bksp annule","Neue Taste · Bksp bricht ab","Нажмите клавишу · Bksp отмена","新しいキー・Bkspで取消","Premi un tasto · Bksp annulla","Naciśnij klawisz · Bksp anuluje"} :
              capture ? Words{"Pulsa la nueva tecla  ·  Esc cancela", "Press a new key  ·  Esc cancels", "Pressione outra tecla  ·  Esc cancela","Nouvelle touche · Échap annule","Neue Taste · Esc bricht ab","Нажмите клавишу · Esc отмена","新しいキー・Escで取消","Premi un tasto · Esc annulla","Naciśnij klawisz · Esc anuluje"} :
              Words{"Enter cambia la tecla  ·  S guarda", "Enter rebinds  ·  S saves", "Enter troca a tecla  ·  S salva","Entrée modifie · S enregistre","Enter ändert · S speichert","Enter меняет · S сохраняет","Enter 変更・S 保存","Invio cambia · S salva","Enter zmienia · S zapisuje"};
            label(static_text(2,msg[l],14,430), 24, 629, 14, editor.failed || conflict || invalid ? 0xFF97B7FF : 0xE2DBEDFF);
        } else if(extraRow(selected)||selected==RPerformanceMode||selected==RExtras) {
            label(static_text(3,extraWarning[l],13,430),24,629,13,0xFFB183FF);
        } else {
            auto hint = [&](int x, int w, const char* k, const Words& t,size_t slot,float available) { box(x, 617, w, 24, 0x353149FF, 5); label(k, x + w / 2, 629, 15, 0xFAF4FFFF, 1); label(static_text(slot,t[l],15,available), x + w + 8, 629, 15, 0xD3CDE2FF); };
            hint(25, 47, "↑ ↓", wordMove,4,72); hint(156, 48, "← →", wordChange,5,108);
            hint(322, 43, p.backKey()==Preferences::escapeVK?"Esc":"Bksp", editor.page ? wordBack : wordCancel,6,74);
        }
    }
    bool edge(int k) { bool was = last[k]; last[k] = down(k) != 0; return !was && last[k]; }
    template <class Save> void frame(const Preferences& prefs, Save save,KeyTiming* timing=nullptr) {
        if (!available()) return;
        if (!owner) {
            const auto before=timing?Clock::now():Clock::time_point{};
            const bool open=edge(hotkey);
            const bool quick=discretionKey&&edge(discretionKey);
            if(timing)timing->record(uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-before).count()),discretionKey?2:1);
            if(quick&&!open){
                char current[128]{}; if(!top(current,sizeof current))discretionRequested=true;
            }
            if(!open)return; // unassigned discretion: exactly one key read, no drawing
            char current[128]{}; if (top(current, sizeof(current))) return;
            owner = push(self, "VicePresence", 1u); if (!owner) return;
            // The first frame uses the existing fallback header. Build the full
            // banner only on a later idle menu frame, away from input/claim work.
            editor.begin(prefs); nextViewportCheck={}; refresh = true; invalid = false; conflict = busy(hotkey);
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
                    else { editor.draft.key = hit; capture = false; refresh=true; }
                }
                draw(); return;
            }
            bool toggle = edge(hotkey), back = edge(editor.draft.backKey()), up = edge(VK_UP), dn = edge(VK_DOWN);
            bool left = edge(VK_LEFT), right = edge(VK_RIGHT), enter = edge(VK_RETURN), commit = edge('S');
            if (toggle || (back && !editor.page)) { close(); return; }
            if (back) { editor.back(); conflict = invalid = false; draw(); return; }
            if(!up&&!dn&&!left&&!right&&!enter&&!commit){
                if(banner==-1&&texture&&image){banner=texture(viceHeader,956,208);if(banner<0)banner=-2;}
                draw();return;
            }
            const auto before=editor.draft;
            if (up || dn) { editor.move(up ? -1 : 1); conflict = invalid = false; }
            else if (commit || (enter && editor.id() == RSave)) {
                int key = editor.draft.key, quick=editor.draft.values[DiscretionKey];
                if(quick&&(quick==key||busy(quick))){conflict=true;editor.page=discretionPage;editor.row=discretionRow;}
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
