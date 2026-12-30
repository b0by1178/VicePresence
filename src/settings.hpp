#pragma once
// User preferences (VicePresence.user.ini), migration from 0.7.x and the menu editor model.
#include "core.hpp"
#include <array>
namespace vp {


// Preference slots. The order is also the serialisation order.
enum Pref : int { Lang, Enabled, Privacy, Elapsed, ShowCharacter, ShowWanted, ShowMission, ShowZone, ShowVehicle, ShowMoney, ShowImages, DiscordLang, Log, Perf, AutoPrivacy, LocationFormat, CharacterFormat, ExtraSpeed, ExtraType, ExtraDrive, ExtraClock, ExtraWeather, ExtraWeapon, ExtraMission, Adaptive, Protection, Suspend, PreciseLocation, SpeedUnit, TextStyle, PerformanceMode, Spoiler, PrivacyTimer, DiscretionKey, BackKey, EnvironmentAll, MinimalIcons, ClockFormat, ExtraActivity, Distribution, MenuScale, PrefCount };
inline constexpr const char* keys[PrefCount] = {
    "general.slanguage", "general.benabled", "general.bprivacymode", "general.belapsedtime",
    "show.bcharacter", "show.bwanted", "show.bmission", "show.bzone", "show.bvehicle", "show.bmoney", "images.iimagemode",
    "general.sdiscordlanguage", "diagnostics.blog", "diagnostics.bperf",
    "general.bautoprivacy", "custom.ilocationformat", "custom.icharacterformat",
    "extras.bspeed", "extras.bvehicletype", "extras.bdrivetime", "extras.bgameclock",
    "extras.bweather", "extras.bweapon", "extras.bmissionname",
    "performance.badaptivesampling", "performance.badaptiveprotection", "performance.bsuspendwhendiscorddown", "custom.ipreciselocation", "custom.ispeedunit", "custom.itextstyle", "performance.iprofile", "general.bspoilermode", "general.bprivacytimer", "general.idiscretionkeyvk", "general.ibackkeyvk", "extras.benvironmentallformats", "extras.bminimalicons", "extras.bclock12h", "extras.bdynamicactivities", "custom.idistribution", "general.imenuscale"};
// Default when neither VicePresence.ini nor the user file sets a flag.
inline constexpr bool defaults[PrefCount] = {false, true, false, true, true, true, true, true, true, false, true, false, false, false, false, false, false, false, false, false, false, false, false, false, true, true, true};
static_assert(!defaults[ExtraActivity], "Dynamic activities must be opt-in");
// 0.7.0/0.7.1 iCustomMask: bit j held the old preference slot j. Only the slots that still exist migrate.
// Old slots: 2 privacy, 3 character, 4 wanted, 5 mission, 6 money, 8 elapsed, 9 images, 10 zone,
// 11 dynamic activities (removed), 12 vehicle, 13 speed (removed).
struct MaskBit { Pref pref; int bit; };
inline constexpr MaskBit legacyMask[] = {{Privacy, 2}, {ShowCharacter, 3}, {ShowWanted, 4}, {ShowMission, 5}, {ShowMoney, 6},
                                         {Elapsed, 8}, {ShowZone, 10}, {ShowVehicle, 12}};

struct Migration {
    int obsolete = 0;      // keys dropped from the user file
    bool fromMask = false; // at least one value recovered from iCustomMask
    bool needed() const { return obsolete > 0 || fromMask; }
};

struct Preferences {
    std::array<int, PrefCount> values{};
    int key = 116; // VK_F5
    static constexpr int backspaceVK=8, escapeVK=27;
    int backKey() const { return values[BackKey]==escapeVK ? escapeVK : backspaceVK; }
    static bool bindable(int k) { return (k >= 112 && k <= 123) || (k >= 65 && k <= 90 && k != 83) || (k >= 48 && k <= 57); }
    static std::string keyName(int k) { if (k >= 112 && k <= 123) return "F" + std::to_string(k - 111); return bindable(k) ? std::string(1, char(k)) : "F5"; }
    int lang() const { return values[Lang]; }
    int discordLang() const { return values[DiscordLang] ? values[DiscordLang] - 1 : lang(); }
    bool operator==(const Preferences& o) const { return values == o.values && key == o.key; }
    bool operator!=(const Preferences& o) const { return !(*this == o); }

    // Only settings read by the activity renderer or the worker's enable gate.
    // Diagnostic, sampling and key settings do not require rebuilding the presence.
    bool same_activity(const Preferences& o) const {
        for(auto k:{Lang,Enabled,Privacy,Elapsed,ShowCharacter,ShowWanted,ShowMission,
                   ShowZone,ShowVehicle,ShowMoney,ShowImages,DiscordLang,AutoPrivacy,
                   LocationFormat,CharacterFormat,ExtraSpeed,ExtraType,ExtraDrive,
                   ExtraClock,ExtraWeather,ExtraWeapon,ExtraMission,PreciseLocation,SpeedUnit,
                   TextStyle,Spoiler,PrivacyTimer,EnvironmentAll,MinimalIcons,ClockFormat,ExtraActivity,Distribution})
            if(values[k]!=o.values[k])return false;
        return true;
    }

    static Preferences load(const Config& base, const Config& over = {}, Migration* m = nullptr) {
        Preferences p;
        const int mask = over.integer("general.icustommask", -1, -1, 16383);
        auto k = over.integer("general.imenukeyvk", base.integer("general.imenukeyvk", 116, 0, 255), 0, 255);
        if (bindable(k)) p.key = k;
        for (int i = 0; i < PrefCount; ++i) {
            const std::string_view key = keys[i];
            const bool hasOverride=over.v.find(key)!=over.v.end();
            const Config& src=hasOverride?over:base;
            if(i==ShowImages){
                // User's explicit new mode > old saved switch > old mask > base.
                if(hasOverride||over.find("show.bimages")!=over.v.end())p.values[i]=over.image_mode();
                else if(mask>=0){p.values[i]=(mask&(1<<9))?ImageOriginal:ImageDefault;if(m)m->fromMask=true;}
                else p.values[i]=base.image_mode();
                continue;
            }
            if(i==PreciseLocation){p.values[i]=src.integer(key,0,0,3);continue;}
            if(i==LocationFormat||i==CharacterFormat||i==PerformanceMode) { p.values[i]=src.integer(key,0,0,2); continue; }
            if(i==Distribution){p.values[i]=src.integer(key,2,0,2);continue;}
            if(i==MenuScale){p.values[i]=src.integer(key,0,0,4);continue;}
            if(i==TextStyle){p.values[i]=src.integer(key,0,0,3);continue;}
            if(i==BackKey){p.values[i]=src.integer(key,backspaceVK,0,255)==escapeVK?escapeVK:backspaceVK;continue;}
            if(i==DiscretionKey){int vk=src.integer(key,0,0,255);p.values[i]=(vk>=112&&vk<=123&&vk!=p.key)?vk:0;continue;}
            if (i == Lang || i == DiscordLang) {
                auto value = lower(src.get(key));
                for (int j = 0; j < LanguageCount; ++j) if (value == codes[j] || (j==6&&value=="ja")) p.values[i] = i == Lang ? j : j + 1;
                continue;
            }
            bool fromMask = false;
            if (!hasOverride && mask >= 0)
                for (auto mb : legacyMask) if (mb.pref == i) { p.values[i] = (mask >> mb.bit) & 1; fromMask = true; }
            if (fromMask) { if (m) m->fromMask = true; continue; }
            p.values[i]=hasOverride?over.flag(key,base.flag(key,defaults[i])):base.flag(key,defaults[i]);
        }
        if (!over.flag("general.bmissionmemory") || !base.flag("general.bmissionmemory")) p.values[ShowMission]=0;
        if (m) for (auto& kv : over.v) if (kv.first != "general.imenukeyvk" && kv.first != "show.bimages" && std::find(std::begin(keys), std::end(keys), kv.first) == std::end(keys)) ++m->obsolete;
        return p;
    }
    std::string value(int i) const {
        if (i == DiscordLang) return values[i] ? codes[values[i] - 1] : "sync";
        if (i == Lang) return codes[lang()];
        if (i == ShowImages) return std::to_string(image_mode_ini(values[i]));
        if (i == BackKey) return std::to_string(backKey());
        return std::to_string(values[i]);
    }
    std::string serialize() const {
        std::string out; out.reserve(1024);
        for (std::string_view section : {"general", "show", "custom", "extras", "performance", "diagnostics", "images"}) {
            out += "["; out += section; out += "]\r\n";
            if (section == "general") out += "iMenuKeyVK=" + std::to_string(key) + "\r\n";
            for (int i = 0; i < PrefCount; ++i) {
                const std::string_view k=keys[i]; const auto pos=k.find('.');
                if(k.substr(0,pos)==section){out+=k.substr(pos+1);out+='=';out+=value(i);out+="\r\n";}
            }
        }
        return out;
    }
    Config apply(const Config& base) const {
        Config c = base;
        for (int i = 0; i < PrefCount; ++i) c.v[keys[i]] = value(i);
        if (values[Spoiler]) {c.v["show.bmission"]="0";c.v["show.bcharacter"]="0";}
        if (values[ShowImages]==ImageDefault) for (auto k : {"slarge", "sjason", "slucia", "smandy"}) c.v[std::string("images.") + k] = "";
        const int langId = discordLang();
        if(langId) for(const auto& t:activityTranslations)
            c.v[std::string("text.")+t.key]=base.get(std::string("text.")+codes[langId]+"."+t.key,t.words[langId]);
        return c;
    }
};

// Menu rows. Each row is a label; rows bound to a preference cycle its value.
enum Row : int { RLang, RKey, REnabled, RPrivacy, RElapsed, RCharacter, RWanted, RMission, RZone, RVehicle, RMoney, RImages,
                 RDiscordLang, RLog, RPerf, RAutoPrivacy, RLocationFormat, RCharacterFormat, RExtraSpeed, RExtraType, RExtraDrive,
                 RExtraClock, RExtraWeather, RExtraWeapon, RExtraMission, RAdaptive, RProtection, RSuspend, RResetTime, RRestore,
                 RSave, RGeneral, RPresence, RLanguages, RCustom, RExtras, RPerformance, RAdvanced, RBack, RTitle, RPreciseLocation, RSpeedUnit, RTextStyle, RPerformanceMode, RSpoiler, RPrivacyTimer, RDiscretionKey, RBackKey, REnvironmentAll, RMinimalIcons, RClockFormat, RExtraActivity, RDistribution, RMenuScale, RWeatherProvider, RowCount };
inline constexpr Words labels[RowCount] = {
    {"Idioma del menú", "Menu language", "Idioma do menu", "Langue du menu", "Menüsprache", "Язык меню", "メニュー言語", "Lingua menu", "Język menu"}, {"Tecla de apertura", "Menu key", "Tecla de abertura", "Touche du menu", "Menütaste", "Клавиша меню", "メニューキー", "Tasto menu", "Klawisz menu"},
    {"Activar VicePresence", "Enable VicePresence", "Ativar VicePresence", "Activer VicePresence", "VicePresence aktivieren", "Включить VicePresence", "VicePresence を有効化", "Attiva VicePresence", "Włącz VicePresence"}, {"Modo privacidad", "Privacy mode", "Modo privacidade", "Mode privé", "Privatmodus", "Приватный режим", "プライバシーモード", "Modalità privacy", "Tryb prywatny"},
    {"Mostrar tiempo de juego", "Show elapsed time", "Mostrar tempo de jogo", "Afficher le temps", "Spielzeit anzeigen", "Показывать время", "プレイ時間を表示", "Mostra tempo di gioco", "Pokaż czas gry"},
    {"Mostrar personaje", "Show character", "Mostrar personagem", "Afficher le personnage", "Figur anzeigen", "Показывать персонажа", "キャラクターを表示", "Mostra personaggio", "Pokaż postać"}, {"Mostrar nivel de búsqueda", "Show wanted level", "Mostrar nível de procurado", "Indice de recherche", "Fahndungslevel anzeigen", "Показывать розыск", "手配度を表示", "Mostra livello ricercato", "Pokaż poziom pościgu"},
    {"Mostrar misión", "Show mission", "Mostrar missão", "Afficher la mission", "Mission anzeigen", "Показывать задание", "ミッションを表示", "Mostra missione", "Pokaż misję"}, {"Mostrar ubicación", "Show location", "Mostrar localização", "Afficher le lieu", "Ort anzeigen", "Показывать место", "場所を表示", "Mostra luogo", "Pokaż lokalizację"},
    {"Mostrar vehículo", "Show vehicle", "Mostrar veículo", "Afficher le véhicule", "Fahrzeug anzeigen", "Показывать транспорт", "車両を表示", "Mostra veicolo", "Pokaż pojazd"}, {"Mostrar dinero total", "Show total money", "Mostrar dinheiro total", "Afficher l’argent total", "Gesamtgeld anzeigen", "Показывать деньги", "所持金合計を表示", "Mostra denaro totale", "Pokaż pieniądze"},
    {"Imagen de Discord", "Discord image", "Imagem do Discord", "Image Discord", "Discord-Bild", "Изображение Discord", "Discord 画像", "Immagine Discord", "Obraz Discord"},
    {"Idioma de Discord", "Discord language", "Idioma do Discord", "Langue Discord", "Discord-Sprache", "Язык Discord", "Discord の言語", "Lingua Discord", "Język Discord"},
    {"Registro de diagnóstico", "Diagnostic log", "Registro de diagnóstico", "Journal de diagnostic", "Diagnoseprotokoll", "Журнал диагностики", "診断ログ", "Registro diagnostico", "Dziennik diagnostyczny"}, {"Medición de rendimiento", "Performance timing", "Medição de desempenho", "Mesure des performances", "Leistungsmessung", "Замер производительности", "性能計測", "Misura prestazioni", "Pomiar wydajności"},
    {"Privacidad automática", "Automatic privacy", "Privacidade automática", "Confidentialité auto", "Auto-Privatsphäre", "Автоприватность", "自動プライバシー", "Privacy automatica", "Automatyczna prywatność"},
    {"Formato de ubicación", "Location format", "Formato de localização", "Format du lieu", "Ortsformat", "Формат места", "場所の形式", "Formato luogo", "Format lokalizacji"}, {"Formato de personaje", "Character format", "Formato de personagem", "Format du personnage", "Figurenformat", "Формат персонажа", "キャラ表示形式", "Formato personaggio", "Format postaci"},
    {"Velocidad del vehículo", "Vehicle speed", "Velocidade do veículo", "Vitesse du véhicule", "Fahrzeugtempo", "Скорость транспорта", "車両速度", "Velocità veicolo", "Prędkość pojazdu"}, {"Tipo de vehículo", "Vehicle type", "Tipo de veículo", "Type de véhicule", "Fahrzeugtyp", "Тип транспорта", "車両タイプ", "Tipo veicolo", "Typ pojazdu"},
    {"Tiempo conduciendo", "Driving time", "Tempo dirigindo", "Temps de conduite", "Fahrzeit", "Время за рулём", "運転時間", "Tempo alla guida", "Czas jazdy"}, {"Hora del juego", "Game clock", "Hora do jogo", "Heure du jeu", "Spieluhr", "Время в игре", "ゲーム内時刻", "Ora di gioco", "Godzina w grze"},
    {"Clima", "Weather", "Clima", "Météo", "Wetter", "Погода", "天気", "Meteo", "Pogoda"}, {"Arma equipada", "Equipped weapon", "Arma equipada", "Arme équipée", "Ausgerüstete Waffe", "Оружие в руках", "装備武器", "Arma equipaggiata", "Wyposażona broń"},
    {"Nombre de misión", "Mission name", "Nome da missão", "Nom de mission", "Missionsname", "Название задания", "ミッション名", "Nome missione", "Nazwa misji"},
    {"Muestreo adaptativo", "Adaptive sampling", "Amostragem adaptativa", "Échantillonnage adaptatif", "Adaptive Abfragen", "Адаптивный опрос", "自動サンプリング", "Campionamento adattivo", "Próbkowanie adaptacyjne"}, {"Protección adaptativa", "Adaptive protection", "Proteção adaptativa", "Protection adaptative", "Adaptiver Schutz", "Адаптивная защита", "自動保護", "Protezione adattiva", "Ochrona adaptacyjna"},
    {"Suspender sin Discord", "Suspend without Discord", "Suspender sem Discord", "Suspendre sans Discord", "Ohne Discord pausieren", "Пауза без Discord", "Discord 切断時停止", "Sospendi senza Discord", "Wstrzymaj bez Discorda"},
    {"Reiniciar tiempo de sesión", "Reset session timer", "Reiniciar tempo da sessão", "Réinitialiser le temps", "Sitzungszeit zurücksetzen", "Сбросить таймер", "セッション時間をリセット", "Azzera tempo sessione", "Resetuj czas sesji"}, {"Restaurar valores", "Restore defaults", "Restaurar padrão", "Valeurs par défaut", "Standards wiederherstellen", "Сброс настроек", "初期設定に戻す", "Ripristina predefiniti", "Przywróć domyślne"},
    {"Guardar y cerrar", "Save and close", "Salvar e fechar", "Enregistrer et fermer", "Speichern und schließen", "Сохранить и закрыть", "保存して閉じる", "Salva e chiudi", "Zapisz i zamknij"},
    {"General", "General", "Geral", "Général", "Allgemein", "Общие", "一般", "Generale", "Ogólne"}, {"Presencia de Discord", "Discord presence", "Presença no Discord", "Présence Discord", "Discord-Präsenz", "Активность Discord", "Discord プレゼンス", "Presenza Discord", "Aktywność Discord"},
    {"Idioma", "Language", "Idioma", "Langue", "Sprache", "Язык", "言語", "Lingua", "Język"}, {"Personalización", "Customization", "Personalização", "Personnalisation", "Anpassung", "Настройка", "カスタマイズ", "Personalizzazione", "Personalizacja"},
    {"Extras", "Extras", "Extras", "Extras", "Extras", "Дополнительно", "追加機能", "Extra", "Dodatki"}, {"Rendimiento", "Performance", "Desempenho", "Performances", "Leistung", "Производительность", "パフォーマンス", "Prestazioni", "Wydajność"}, {"Avanzado", "Advanced", "Avançado", "Avancé", "Erweitert", "Расширенные", "詳細設定", "Avanzate", "Zaawansowane"},
    {"Volver", "Back", "Voltar", "Retour", "Zurück", "Назад", "戻る", "Indietro", "Wstecz"}, {"Configuración", "Settings", "Configurações", "Paramètres", "Einstellungen", "Настройки", "設定", "Impostazioni", "Ustawienia"},
    {"Detalle de ubicación","Location detail","Detalhe da localização", "Détail du lieu", "Ortsdetails", "Детализация места", "場所の詳細", "Dettaglio luogo", "Szczegóły lokalizacji"},
    {"Unidad de velocidad","Speed unit","Unidade de velocidade", "Unité de vitesse", "Tempoeinheit", "Единица скорости", "速度単位", "Unità velocità", "Jednostka prędkości"},
    {"Estilo de texto","Text style","Estilo de texto", "Style de texte", "Textstil", "Стиль текста", "テキストスタイル", "Stile testo", "Styl tekstu"},
    {"Modo de rendimiento","Performance mode","Modo de desempenho", "Mode de performance", "Leistungsmodus", "Режим производительности", "性能モード", "Modalità prestazioni", "Tryb wydajności"},
    {"Modo sin spoilers","Spoiler-free mode","Modo sem spoilers", "Sans spoilers", "Spoilerschutz", "Без спойлеров", "ネタバレ防止", "Senza spoiler", "Bez spoilerów"},
    {"Reloj en privacidad","Timer in privacy","Tempo em privacidade", "Temps en mode privé", "Zeit im Privatmodus", "Таймер при приватности", "プライバシー時の時間", "Tempo in privacy", "Czas w trybie prywatnym"},
    {"Tecla de discreción","Discretion key","Tecla de discrição", "Touche de discrétion", "Privatmodus-Taste", "Клавиша приватности", "プライバシーキー", "Tasto discrezione", "Klawisz prywatności"},
    {"Tecla para volver","Back key","Tecla para voltar","Touche retour","Zurück-Taste","Клавиша возврата","戻るキー","Tasto indietro","Klawisz powrotu"},
    {"Clima/hora en todos los estilos","Weather/clock in all styles","Clima/hora em todos os estilos","Météo/heure tous styles","Wetter/Uhr in allen Stilen","Погода/время во всех стилях","全スタイルで天気・時刻","Meteo/ora in tutti gli stili","Pogoda/czas we wszystkich stylach"},
    {"Iconos de clima","Weather icons","Ícones de clima","Icônes météo","Wettersymbole","Значки погоды","天気アイコン","Icone meteo","Ikony pogody"},
    {"Formato de hora","Clock format","Formato da hora","Format horaire","Zeitformat","Формат времени","時刻形式","Formato ora","Format czasu"},
    {"Actividades dinámicas","Dynamic activities","Atividades dinâmicas","Activités dynamiques","Dynamische Aktivitäten","Динамические действия","動的アクティビティ","Attività dinamiche","Dynamiczne aktywności"},
    {"Distribución de Discord","Discord layout","Distribuição do Discord","Disposition Discord","Discord-Layout","Компоновка Discord","Discord 表示配置","Disposizione Discord","Układ Discord"},
    {"Tamaño del menú","Menu size","Tamanho do menu","Taille du menu","Menügröße","Размер меню","メニューサイズ","Dimensione menu","Rozmiar menu"},
    {"Dynamic Weather & Seasons","Dynamic Weather & Seasons","Dynamic Weather & Seasons","Dynamic Weather & Seasons","Dynamic Weather & Seasons","Dynamic Weather & Seasons","Dynamic Weather & Seasons","Dynamic Weather & Seasons","Dynamic Weather & Seasons"}};
inline constexpr int rowSetting[RowCount] = {Lang, -1, Enabled, Privacy, Elapsed, ShowCharacter, ShowWanted, ShowMission, ShowZone, ShowVehicle,
    ShowMoney, ShowImages, DiscordLang, Log, Perf, AutoPrivacy, LocationFormat, CharacterFormat,
    ExtraSpeed, ExtraType, ExtraDrive, ExtraClock, ExtraWeather, ExtraWeapon, ExtraMission, Adaptive, Protection, Suspend,
    -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,PreciseLocation,SpeedUnit,TextStyle,PerformanceMode,Spoiler,PrivacyTimer,DiscretionKey,BackKey,EnvironmentAll,MinimalIcons,ClockFormat,ExtraActivity,Distribution,MenuScale,-1};
inline constexpr int PageCount=8;
struct Page { std::array<int,15> rows; size_t count;
    constexpr const int* begin()const{return rows.data();} constexpr const int* end()const{return rows.data()+count;}
    constexpr size_t size()const{return count;} constexpr int operator[](size_t i)const{return rows[i];}
};
inline constexpr Page pages[PageCount] = {
    {{{RGeneral,RPresence,RLanguages,RCustom,RExtras,RPerformance,RAdvanced,RSave}},8},
    {{{REnabled,RPrivacy,RElapsed,RKey,RBackKey,RMenuScale,RBack,RSave}},8},
    {{{RCharacter,RWanted,RMission,RZone,RVehicle,RMoney,RImages,RBack,RSave}},9},
    {{{RLang,RDiscordLang,RBack,RSave}},4},
    {{{RTextStyle,RLocationFormat,RCharacterFormat,RPreciseLocation,RDistribution,RBack,RSave}},7},
    {{{RExtraSpeed,RSpeedUnit,RExtraType,RExtraDrive,RExtraClock,RClockFormat,RExtraWeather,RWeatherProvider,RMinimalIcons,REnvironmentAll,RExtraWeapon,RExtraMission,RExtraActivity,RBack,RSave}},15},
    {{{RPerformanceMode,RAdaptive,RProtection,RSuspend,RBack,RSave}},6},
    {{{RLog,RPerf,RAutoPrivacy,RSpoiler,RPrivacyTimer,RDiscretionKey,RResetTime,RRestore,RBack,RSave}},10}
};
inline constexpr int pageTitle[PageCount]={RTitle,RGeneral,RPresence,RLanguages,RCustom,RExtras,RPerformance,RAdvanced};
inline constexpr int keyPage=1,keyRow=3,discretionPage=7,discretionRow=5;
inline constexpr bool extraRow(int r){return (r>=RExtraSpeed&&r<=RExtraMission)||r==RExtraActivity;}
inline constexpr Words descriptions[RowCount]={
    {"Idioma de este menú.","Language of this menu.","Idioma deste menu.", "Langue de ce menu.", "Sprache dieses Menüs.", "Язык этого меню.", "メニューの言語。", "Lingua di questo menu.", "Język tego menu."},
    {"Tecla para abrir el menú.","Key to open the menu.","Tecla para abrir o menu.", "Ouvre le menu.", "Öffnet das Menü.", "Открывает меню.", "メニューを開く。", "Apre il menu.", "Otwiera menu."},
    {"Publica la actividad del juego.","Publishes game activity.","Publica a atividade do jogo.", "Publie l’activité du jeu.", "Veröffentlicht Spielaktivität.", "Публикует активность игры.", "ゲーム情報を公開。", "Pubblica attività di gioco.", "Publikuje aktywność gry."},
    {"Oculta datos de la partida.","Hides gameplay details.","Oculta dados da partida.", "Masque les données de jeu.", "Verbirgt Spieldaten.", "Скрывает игровые данные.", "ゲームの詳細を隠す。", "Nasconde dati di gioco.", "Ukrywa dane gry."},
    {"Muestra el contador de sesión.","Shows the session timer.","Mostra o tempo da sessão.", "Affiche le temps de session.", "Zeigt Sitzungszeit.", "Показывает время сессии.", "セッション時間を表示。", "Mostra tempo sessione.", "Pokazuje czas sesji."},
    {"Muestra el personaje activo.","Shows the active character.","Mostra o personagem ativo.", "Affiche le personnage actif.", "Zeigt aktive Figur.", "Показывает активного героя.", "操作キャラを表示。", "Mostra il personaggio attivo.", "Pokazuje aktywną postać."},
    {"Muestra las estrellas de búsqueda.","Shows wanted stars.","Mostra estrelas de procura.", "Affiche les étoiles de recherche.", "Zeigt Fahndungssterne.", "Показывает звёзды розыска.", "手配度の星を表示。", "Mostra le stelle di ricerca.", "Pokazuje gwiazdki pościgu."},
    {"Muestra si estás en una misión.","Shows mission status.","Mostra o estado da missão.", "Affiche le statut de mission.", "Zeigt Missionsstatus.", "Показывает статус задания.", "ミッション状態を表示。", "Mostra lo stato missione.", "Pokazuje stan misji."},
    {"Ubicación aproximada del jugador.","Approximate player location.","Localização aproximada.", "Lieu approximatif du joueur.", "Ungefährer Spielerort.", "Примерное место игрока.", "おおよその現在地。", "Posizione approssimativa.", "Przybliżona lokalizacja."},
    {"Muestra el nombre del vehículo.","Shows the vehicle name.","Mostra o nome do veículo.", "Affiche le nom du véhicule.", "Zeigt Fahrzeugnamen.", "Показывает имя транспорта.", "車両名を表示。", "Mostra il nome del veicolo.", "Pokazuje nazwę pojazdu."},
    {"Muestra el dinero total disponible.","Shows total available money.","Mostra o dinheiro total.", "Affiche le total d’argent.", "Zeigt verfügbares Geld.", "Показывает сумму денег.", "所持金合計を表示。", "Mostra denaro disponibile.", "Pokazuje sumę pieniędzy."},
    {"Elige logo original, predeterminado o URL.","Choose original, default or custom URL.","Escolhe logo original, padrão ou URL.","Choisit logo original, défaut ou URL.","Originallogo, Standard oder URL wählen.","Логотип, стандартное изображение или URL.","従来のロゴ・既定・URLを選択。","Scegli logo originale, predefinito o URL.","Wybierz logo, domyślny obraz lub URL."},
    {"Idioma de la actividad en Discord.","Language of Discord activity.","Idioma da atividade no Discord.", "Langue de l’activité Discord.", "Sprache der Discord-Aktivität.", "Язык активности Discord.", "Discord 活動の言語。", "Lingua dell’attività Discord.", "Język aktywności Discord."},
    {"Registra actividad. S guarda.","Logs activity. S saves.","Registra atividade. S salva.", "Journalise l’activité. S enregistre.", "Protokolliert Aktivität. S speichert.", "Запись активности. S сохраняет.", "活動を記録。S 保存。", "Registra attività. S salva.", "Zapisuje aktywność. S zapisuje."},
    {"Mide rendimiento y crea el log. S guarda.","Measures performance and logs. S saves.","Mede desempenho e grava log. S salva.", "Mesure et journalise. S enregistre.", "Misst und protokolliert. S speichert.", "Замеры в журнале. S сохраняет.", "性能測定・ログ記録。S 保存。", "Misura e registra. S salva.", "Mierzy i zapisuje log. S zapisuje."},
    {"Oculta datos en cinemáticas o fuera de vista.","Hides data in cutscenes or out of view.","Oculta dados em cenas ou fora de vista.", "Masque en cinématique ou hors vue.", "Verbirgt außerhalb der Ansicht.", "Скрывает вне игры и в сценах.", "非表示時やムービーで隠す。", "Nasconde fuori vista o in scena.", "Ukrywa poza widokiem i w scenach."},
    {"Cambia cómo aparece la ubicación.","Changes the location format.","Altera o formato da localização.", "Change le format du lieu.", "Ändert das Ortsformat.", "Меняет формат места.", "場所の表示形式を変更。", "Cambia formato luogo.", "Zmienia format lokalizacji."},
    {"Cambia cómo aparece el personaje.","Changes the character format.","Altera o formato do personagem.", "Change le format du personnage.", "Ändert das Figurenformat.", "Меняет формат героя.", "キャラの表示形式を変更。", "Cambia formato personaggio.", "Zmienia format postaci."},
    {"Velocidad cada 3 s al conducir.","Speed every 3 s when driving.","Velocidade a cada 3 s.", "Vitesse toutes les 3 s en conduite.", "Tempo alle 3 s beim Fahren.", "Скорость каждые 3 с за рулём.", "運転中3秒ごとに速度取得。", "Velocità ogni 3 s alla guida.", "Prędkość co 3 s podczas jazdy."},
    {"Clasifica el vehículo al cambiar.","Classifies a changed vehicle.","Classifica o novo veículo.", "Classe le nouveau véhicule.", "Klassifiziert neue Fahrzeuge.", "Определяет тип при смене.", "車両変更時に分類。", "Classifica il nuovo veicolo.", "Klasyfikuje nowy pojazd."},
    {"Tiempo al volante sin nativas.","Driving time without native calls.","Tempo ao volante sem nativas.", "Temps de conduite sans natives.", "Fahrzeit ohne native Aufrufe.", "Время езды без вызовов.", "追加ネイティブなしで計測。", "Tempo guida senza chiamate native.", "Czas jazdy bez wywołań."},
    {"Lee la hora del juego cada 30 s.","Reads game time every 30 s.","Lê a hora a cada 30 s.", "Lit l’heure toutes les 30 s.", "Liest die Uhr alle 30 s.", "Часы каждые 30 с.", "30秒ごとに時刻を取得。", "Legge l’ora ogni 30 s.", "Odczyt godziny co 30 s."},
    {"Clima base cada 30 s, si se reconoce.","Base weather every 30 s if known.","Clima base a cada 30 s.", "Météo de base toutes les 30 s.", "Basiswetter alle 30 s.", "Погода каждые 30 с.", "30秒ごとに天気を取得。", "Meteo base ogni 30 s.", "Pogoda bazowa co 30 s."},
    {"Indica si llevas un arma equipada.","Shows whether a weapon is held.","Indica se há arma equipada.", "Indique si une arme est tenue.", "Zeigt, ob eine Waffe gehalten wird.", "Показывает наличие оружия.", "武器装備の有無を表示。", "Indica se impugni un’arma.", "Pokazuje, czy trzymasz broń."},
    {"Experimental: título si coincide el script.","Experimental: title if script matches.","Experimental: título se o script coincidir.", "Expérimental : titre si script reconnu.", "Experimentell: Titel bei Skripttreffer.", "Эксперимент: название по скрипту.", "実験的：一致したスクリプト名を使用。", "Sperimentale: titolo se lo script coincide.", "Eksperymentalne: tytuł po dopasowaniu skryptu."},
    {"Adapta intervalos en segundo plano.","Adapts intervals in background.","Adapta intervalos em segundo plano.", "Adapte les intervalles en arrière-plan.", "Passt Hintergrundintervalle an.", "Увеличивает интервалы в фоне.", "バックグラウンドで間隔調整。", "Adatta intervalli in background.", "Dostosowuje odstępy w tle."},
    {"Reduce extras bajo carga sostenida.","Slows extras under sustained load.","Reduz extras sob carga.", "Ralentit les extras sous charge.", "Verlangsamt Extras bei Last.", "Замедляет доп. функции под нагрузкой.", "負荷時に追加機能を抑える。", "Rallenta gli extra sotto carico.", "Spowalnia dodatki pod obciążeniem."},
    {"Detiene consultas si Discord se cierra.","Stops sampling when Discord closes.","Suspende consultas sem Discord.", "Arrête les lectures sans Discord.", "Stoppt Abfragen ohne Discord.", "Останавливает опрос без Discord.", "Discord 切断時に取得停止。", "Ferma letture senza Discord.", "Zatrzymuje odczyty bez Discorda."},
    {"Reinicia el contador al guardar.","Resets the timer when saved.","Reinicia o tempo ao salvar.", "Réinitialise le temps à l’enregistrement.", "Setzt Zeit beim Speichern zurück.", "Сброс таймера при сохранении.", "保存時に時間をリセット。", "Azzera il tempo al salvataggio.", "Resetuje czas po zapisie."},
    {"Restaura opciones al guardar.","Restores options when saved.","Restaura opções ao salvar.", "Restaure les options à l’enregistrement.", "Standards beim Speichern.", "Возвращает настройки при сохранении.", "保存時に初期化。", "Ripristina opzioni al salvataggio.", "Przywraca opcje przy zapisie."},
    {"Aplica y guarda los cambios.","Applies and saves changes.","Aplica e salva as alterações.", "Applique et enregistre.", "Wendet Änderungen an und speichert.", "Применяет и сохраняет.", "変更を適用して保存。", "Applica e salva.", "Stosuje i zapisuje."},
    {"Opciones generales del plugin.","General plugin options.","Opções gerais do plugin.", "Options générales du plugin.", "Allgemeine Plugin-Optionen.", "Общие параметры плагина.", "プラグインの一般設定。", "Opzioni generali del plugin.", "Ogólne opcje wtyczki."},
    {"Información publicada en Discord.","Information published to Discord.","Informações publicadas no Discord.", "Informations publiées sur Discord.", "An Discord gesendete Daten.", "Данные для Discord.", "Discord に公開する情報。", "Dati pubblicati su Discord.", "Dane publikowane na Discordzie."},
    {"Idiomas del menú y actividad.","Menu and activity languages.","Idiomas do menu e da atividade.", "Langues du menu et de l’activité.", "Menü- und Aktivitätssprache.", "Язык меню и активности.", "メニューと活動の言語。", "Lingue menu e attività.", "Języki menu i aktywności."},
    {"Formatos y contador de sesión.","Formats and session timer.","Formatos e tempo da sessão.", "Formats et temps de session.", "Formate und Sitzungszeit.", "Форматы и таймер.", "表示形式と時間。", "Formati e tempo sessione.", "Formaty i czas sesji."},
    {"Opciones adicionales voluntarias.","Optional additional features.","Recursos adicionais opcionais.", "Fonctions supplémentaires facultatives.", "Optionale Zusatzfunktionen.", "Дополнительные функции.", "任意の追加機能。", "Funzioni aggiuntive facoltative.", "Opcjonalne funkcje dodatkowe."},
    {"Ajustes de rendimiento.","Performance settings.","Opções de desempenho.", "Réglages de performance.", "Leistungseinstellungen.", "Настройки производительности.", "性能設定。", "Impostazioni prestazioni.", "Ustawienia wydajności."},
    {"Diagnóstico y registro.","Diagnostics and logging.","Diagnóstico e registro.", "Diagnostic et journal.", "Diagnose und Protokoll.", "Диагностика и журнал.", "診断とログ。", "Diagnostica e registro.", "Diagnostyka i dziennik."},
    {"Regresa al menú anterior.","Returns to the previous menu.","Volta ao menu anterior.", "Retour au menu précédent.", "Zurück zum vorherigen Menü.", "Вернуться в предыдущее меню.", "前のメニューに戻る。", "Torna al menu precedente.", "Wróć do poprzedniego menu."},
    {"Configuración de VicePresence.","VicePresence settings.","Configuração do VicePresence.", "Paramètres de VicePresence.", "VicePresence-Einstellungen.", "Настройки VicePresence.", "VicePresence の設定。", "Impostazioni VicePresence.", "Ustawienia VicePresence."},
    {"Zona, localidad, jerarquía o ciudad + zona.","Area, locality, hierarchy or city + area.","Área, localidade, hierarquia ou cidade + área.", "Zone, localité, hiérarchie ou ville + zone.", "Gebiet, Ort, Hierarchie oder Stadt + Gebiet.", "Район, город, иерархия или город + район.", "エリア・都市・階層・都市＋エリア。", "Zona, località, gerarchia o città + zona.", "Obszar, miejscowość, hierarchia lub miasto + obszar."},
    {"Cambia entre km/h y mph.","Switches between km/h and mph.","Alterna entre km/h e mph.", "Alterner km/h et mph.", "Wechselt km/h und mph.", "Выбор км/ч или миль/ч.", "km/h と mph を切替。", "Alterna km/h e mph.", "Przełącz km/h i mph."},
    {"Cambia el estilo de la actividad.","Changes the activity wording.","Altera o texto da atividade.", "Change le texte de l’activité.", "Ändert den Aktivitätstext.", "Меняет стиль активности.", "活動テキストの形式を変更。", "Cambia lo stile dell’attività.", "Zmienia tekst aktywności."},
    {"Ajusta los intervalos de consulta.","Adjusts sampling intervals.","Ajusta os intervalos de leitura.", "Ajuste les intervalles de lecture.", "Ändert die Abfrageintervalle.", "Меняет интервалы опроса.", "取得間隔を調整。", "Regola gli intervalli di lettura.", "Dostosowuje odstępy odczytu."},
    {"Oculta misión y personaje.","Hides mission and character.","Oculta missão e personagem.", "Masque mission et personnage.", "Verbirgt Mission und Figur.", "Скрывает задание и персонажа.", "ミッションとキャラを隠す。", "Nasconde missione e personaggio.", "Ukrywa misję i postać."},
    {"Mantiene el reloj en modo privacidad.","Keeps timer in privacy mode.","Mantém relógio em privacidade.", "Garde le temps en mode privé.", "Behält Zeit im Privatmodus.", "Сохраняет таймер при приватности.", "プライバシー時も時間表示。", "Mantiene il tempo in privacy.", "Zachowuje czas w trybie prywatnym."},
    {"Alterna privacidad; sin tecla por defecto.","Toggles privacy; unassigned by default.","Alterna privacidade; sem tecla por padrão.", "Bascule la confidentialité, touche facultative.", "Privatmodus umschalten, Taste optional.", "Переключает приватность; клавиша необязательна.", "プライバシー切替・初期値なし。", "Attiva privacy, tasto facoltativo.", "Przełącza prywatność; klawisz opcjonalny."},
    {"Vuelve o cancela sin guardar.","Go back or cancel without saving.","Volta ou cancela sem salvar.","Revient ou annule sans enregistrer.","Zurück oder ohne Speichern abbrechen.","Назад или отмена без сохранения.","前の画面に戻る・保存せず終了。","Torna o annulla senza salvare.","Wróć lub anuluj bez zapisu."},
    {"Permite clima y hora también fuera de Inmersivo.","Allows weather/clock outside Immersive.","Permite clima/hora fora de Imersivo.","Météo/heure hors Immersif.","Wetter/Uhr auch außerhalb Immersiv.","Погода/время и вне погружения.","没入型以外でも天気・時刻を表示。","Meteo/ora anche fuori da Immersivo.","Pogoda/czas także poza immersją."},
    {"Añade símbolos discretos al clima.","Adds subtle weather symbols.","Adiciona símbolos de clima.","Ajoute des symboles météo discrets.","Dezente Wettersymbole.","Неброские значки погоды.","控えめな天気記号。","Aggiunge simboli meteo discreti.","Dodaje subtelne ikony pogody."},
    {"Elige reloj de 12 o 24 horas.","Selects 12- or 24-hour clock.","Escolhe 12 ou 24 horas.","Choisit 12 ou 24 heures.","12- oder 24-Stunden-Uhr.","12- или 24-часовой формат.","12/24時間表示を選択。","Sceglie 12 o 24 ore.","Wybiera zegar 12- lub 24-godzinny."},
    {"Adapta el texto al caminar, correr o nadar.","Adapts text to walking, running or swimming.","Adapta o texto ao andar, correr ou nadar.","Adapte le texte à la marche, course ou nage.","Passt Text an Gehen, Laufen, Schwimmen an.","Текст по ходьбе, бегу или плаванию.","歩行・走行・水泳に合わせて表示。","Adatta il testo a cammino, corsa o nuoto.","Dostosowuje tekst do chodu, biegu lub pływania."},
    {"Organiza los extras de Discord.","Arranges Discord extras.","Organiza extras do Discord.","Organise les extras Discord.","Ordnet Discord-Extras.","Распределяет доп. данные Discord.","Discord の追加情報を配置。","Organizza gli extra Discord.","Porządkuje dodatki Discord."},
    {"Escala el menú sin deformarlo.","Scales the menu without distortion.","Escala o menu sem distorção.","Redimensionne sans déformer.","Skaliert ohne Verzerrung.","Масштабирует без искажений.","比率を保って拡大・縮小。","Ridimensiona senza deformare.","Skaluje bez zniekształceń."},
    {"Clima compatible · lagman (kGierek).","Compatible weather mod · lagman (kGierek).","Mod de clima compatível · lagman (kGierek).","Mod météo compatible · lagman (kGierek).","Kompatibler Wettermod · lagman (kGierek).","Совместимый мод погоды · lagman (kGierek).","対応天気Mod・lagman (kGierek)","Mod meteo compatibile · lagman (kGierek).","Zgodny mod pogody · lagman (kGierek)."}};
static_assert(std::size(labels)==RowCount && std::size(descriptions)==RowCount && std::size(keys)==PrefCount);
static_assert(rowSetting[RDistribution]==Distribution && rowSetting[RMenuScale]==MenuScale);
static_assert(rowSetting[RExtraMission]==ExtraMission && rowSetting[RBackKey]==BackKey && pages[5].size()==15 && rowSetting[RExtraActivity]==ExtraActivity);
inline bool row_available(int row,const Preferences& p) {
    switch(row){
        case RSpeedUnit:return p.values[ExtraSpeed];
        case RClockFormat:return p.values[ExtraClock];
        case RMinimalIcons:return p.values[ExtraWeather];
        case REnvironmentAll:return p.values[ExtraClock]||p.values[ExtraWeather];
        case RExtraMission:return p.values[ShowMission]&&!p.values[Spoiler];
        default:return true;
    }
}
struct Editor {
    Preferences draft{};
    int row = 0, page = 0;
    bool failed = false, resetTime=false, confirmExtra=false;
    bool weatherProvider=true;
    bool available(int i) const { return (weatherProvider||i!=RExtraWeather||draft.values[ExtraWeather])&&row_available(i,draft); }
    void begin(const Preferences& p) { draft = p; page = row = 0; failed = resetTime = confirmExtra = false; }
    int id() const { return pages[page][size_t(row)]; }
    void back() { row = page ? page - 1 : 0; page = 0; failed = confirmExtra = false; }
    void move(int d) { int count = int(pages[page].size()); row = (row + d + count) % count; failed = confirmExtra = false; }
    void change(int d) {
        int i = id(); failed = false;
        if (i >= RGeneral && i <= RAdvanced) { page = i - RGeneral + 1; row = 0; return; }
        if (i == RBack) { back(); return; }
        if(i==RResetTime){resetTime=true;return;}
        if(i==RRestore){draft=Preferences::load(Config{});return;}
        int k = rowSetting[i]; if (k < 0 || !available(i)) return;
        if(((extraRow(i)&&!draft.values[k])||(i==RPerformanceMode&&(draft.values[k]+3+d)%3!=0))&&!confirmExtra){confirmExtra=true;return;}
        confirmExtra=false;
        if(k==ShowImages){draft.values[k]=image_mode_from_ini((image_mode_ini(draft.values[k])+3+d)%3);return;}
        if(k==BackKey){draft.values[k]=draft.backKey()==Preferences::backspaceVK?Preferences::escapeVK:Preferences::backspaceVK;return;}
        if(k==DiscretionKey){
            // Cycle unassigned and F1–F12, skipping the menu key. The menu checks conflicts before saving.
            int index=draft.values[k]?draft.values[k]-111:0;
            do{index=(index+13+d)%13;}while(index&&index+111==draft.key);
            draft.values[k]=index?index+111:0;return;
        }
        int count = k == Lang ? LanguageCount : k == DiscordLang ? LanguageCount+1 : (k==TextStyle||k==PreciseLocation)?4 : (k==MenuScale)?5:(k==LocationFormat||k==CharacterFormat||k==PerformanceMode||k==Distribution)?3:2;
        auto& v = draft.values[size_t(k)]; v = (v + count + d) % count;
    }
};
}
