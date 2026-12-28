#pragma once
#include <array>
#include <string_view>
namespace vp {
inline constexpr int LanguageCount=9;
inline constexpr const char* codes[]={"es","en","pt","fr","de","ru","jp","it","pl"};
inline constexpr const char* languages[]={"Español","English","Português","Français","Deutsch","Русский","日本語","Italiano","Polski"};
struct Words {
    const char* v[LanguageCount];
    constexpr Words(const char* es,const char* en,const char* pt,
                    const char* fr=nullptr,const char* de=nullptr,const char* ru=nullptr,const char* jp=nullptr,const char* it=nullptr,const char* pl=nullptr):
        v{es,en,pt,fr?fr:en,de?de:en,ru?ru:en,jp?jp:en,it?it:en,pl?pl:en} {}
    constexpr const char* operator[](int l) const { return v[l>=0&&l<LanguageCount?l:1]; }
};
inline int language_id(std::string_view s) {
    if(s=="ja") return 6;
    for(int i=0;i<LanguageCount;++i)if(s==codes[i])return i;
    return 0;
}
inline constexpr Words yesText{"Sí","Yes","Sim","Oui","Ja","Да","はい","Sì","Tak"};
inline constexpr Words noText{"No","No","Não","Non","Nein","Нет","いいえ","No","Nie"};
inline constexpr Words unavailableText{"No disponible","Unavailable","Indisponível","Indisponible","Nicht verfügbar","Недоступно","利用不可","Non disponibile","Niedostępne"};
inline constexpr Words offText{"Sin asignar","Unassigned","Sem tecla","Non attribuée","Nicht belegt","Не назначена","未設定","Non assegnato","Nieprzypisany"};
inline constexpr Words syncedText{"Sincronizado","Synced","Sincronizado","Synchronisé","Synchronisiert","Синхронно","同期","Sincronizzato","Synchronizowany"};
inline constexpr Words warningText{"Puede afectar al rendimiento. Confirma.","May affect performance. Confirm.","Pode afetar o desempenho. Confirme.","Impact possible. Confirmer.","Leistung kann sinken. Bestätigen.","Может снизить FPS. Подтвердите.","性能に影響する場合あり。確認。","Possibile calo prestazioni. Conferma.","Możliwy spadek wydajności. Potwierdź."};
inline constexpr Words extraWarning{"Opcional · posible impacto en rendimiento","Optional · possible performance impact","Opcional · impacto no desempenho","Optionnel · impact possible","Optional · mögliche Leistungseinbuße","Дополнительно · влияет на FPS","任意機能・性能に影響する場合あり","Opzionale · possibile impatto","Opcjonalne · możliwy wpływ na FPS"};
inline constexpr Words disabledText{"Actividad desactivada","Activity disabled","Atividade desativada","Activité désactivée","Aktivität deaktiviert","Активность выключена","アクティビティ無効","Attività disattivata","Aktywność wyłączona"};
inline constexpr Words connectedText{"Conectado","Connected","Conectado","Connecté","Verbunden","Подключено","接続済み","Connesso","Połączono"};
inline constexpr Words pendingText{"Sin confirmar","Not confirmed","Não confirmado","Non confirmé","Unbestätigt","Не подтверждено","未確認","Non confermato","Niepotwierdzone"};
inline constexpr Words previewText{"VISTA PREVIA EN DISCORD","DISCORD PREVIEW","PRÉVIA NO DISCORD","APERÇU DISCORD","DISCORD-VORSCHAU","ПРЕДПРОСМОТР DISCORD","DISCORD プレビュー","ANTEPRIMA DISCORD","PODGLĄD DISCORD"};
inline constexpr Words styles[]={{"Clásico","Classic","Clássico","Classique","Klassisch","Классика","クラシック","Classico","Klasyczny"},{"Compacto","Compact","Compacto","Compact","Kompakt","Компактно","コンパクト","Compatto","Kompaktowy"},{"Inmersivo","Immersive","Imersivo","Immersif","Atmosphärisch","Погружение","没入型","Immersivo","Immersyjny"},{"Neutral","Neutral","Neutro","Neutre","Neutral","Нейтрально","中立","Neutro","Neutralny"}};
inline constexpr Words profiles[]={{"Ultraligero","Ultra light","Ultraleve","Ultra léger","Ultraleicht","Ультралёгкий","超軽量","Ultraleggero","Ultralekki"},{"Equilibrado","Balanced","Equilibrado","Équilibré","Ausgewogen","Баланс","バランス","Bilanciato","Zrównoważony"},{"Detallado","Detailed","Detalhado","Détaillé","Detailliert","Подробно","詳細","Dettagliato","Szczegółowy"}};
inline constexpr Words locationLevels[]={{"Zona","Area","Área","Zone","Gebiet","Район","エリア","Zona","Obszar"},{"Ciudad","City","Cidade","Ville","Stadt","Город","都市","Città","Miasto"},{"Región + zona","Region + area","Região + área","Région + zone","Region + Gebiet","Регион + район","地域＋エリア","Regione + zona","Region + obszar"}};

struct ActivityTranslation {const char* key; Words words;};
inline constexpr ActivityTranslation activityTranslations[]={
    {"szone", {"Explorando {zone}", "Exploring {zone}", "Explorando {zone}", "Exploration de {zone}", "Erkundet {zone}", "Исследует {zone}", "{zone}を探索中", "Esplorando {zone}", "Eksploruje {zone}"}},
    {"szonemission", {"En misión en {zone}", "On a mission in {zone}", "Em missão em {zone}", "En mission à {zone}", "Auf Mission in {zone}", "Задание в {zone}", "{zone}でミッション中", "In missione a {zone}", "Na misji w {zone}"}},
    {"szonewanted", {"Huyendo de la policía en {zone}", "Evading police in {zone}", "Fugindo da polícia em {zone}", "Fuit la police à {zone}", "Flieht vor der Polizei in {zone}", "Уходит от полиции в {zone}", "{zone}で警察から逃走中", "In fuga dalla polizia a {zone}", "Ucieka przed policją w {zone}"}},
    {"szonedriving", {"Conduciendo por {zone}", "Driving through {zone}", "Dirigindo por {zone}", "Conduit à {zone}", "Fährt durch {zone}", "За рулём в {zone}", "{zone}をドライブ中", "Alla guida a {zone}", "Jedzie przez {zone}"}},
    {"sdriving", {"Conduciendo", "Driving", "Dirigindo", "Au volant", "Am Steuer", "За рулём", "ドライブ中", "Alla guida", "Prowadzi"}},
    {"sfleeing", {"Huyendo de la policía", "Evading police", "Fugindo da polícia", "Fuit la police", "Flieht vor der Polizei", "Уходит от полиции", "警察から逃走中", "In fuga dalla polizia", "Ucieka przed policją"}},
    {"sdetails", {"Jugando con {character}", "Playing as {character}", "Jogando com {character}", "Joue avec {character}", "Spielt als {character}", "Играет за {character}", "{character}でプレイ中", "Gioca con {character}", "Gra jako {character}"}},
    {"sdetailsmission", {"En misión con {character}", "On a mission with {character}", "Em missão com {character}", "En mission avec {character}", "Auf Mission mit {character}", "Задание за {character}", "{character}でミッション中", "In missione con {character}", "Na misji z {character}"}},
    {"sdetailsanyone", {"En Vice City", "In Vice City", "Em Vice City", "À Vice City", "In Vice City", "В Вайс-Сити", "バイスシティ", "A Vice City", "W Vice City"}},
    {"sdetailsanyonemission", {"En misión", "On a mission", "Em missão", "En mission", "Auf Mission", "На задании", "ミッション中", "In missione", "Na misji"}},
    {"sstate", {"{money}", "{money}", "{money}", "{money}", "{money}", "{money}", "{money}", "{money}", "{money}"}},
    {"sstatewanted", {"{wanted} · {money}", "{wanted} · {money}", "{wanted} · {money}", "{wanted} · {money}", "{wanted} · {money}", "{wanted} · {money}", "{wanted} · {money}", "{wanted} · {money}", "{wanted} · {money}"}},
    {"swanted", {"Buscado {stars}", "Wanted {stars}", "Procurado {stars}", "Recherché {stars}", "Gesucht {stars}", "Розыск {stars}", "手配度 {stars}", "Ricercato {stars}", "Poszukiwany {stars}"}},
    {"sdead", {"Eliminado", "Wasted", "Eliminado", "Éliminé", "Erledigt", "Потрачено", "死亡", "Eliminato", "Zlikwidowany"}},
    {"spaused", {"En pausa", "Paused", "Em pausa", "En pause", "Pausiert", "Пауза", "一時停止", "In pausa", "Pauza"}},
    {"smap", {"Consultando el mapa", "Checking the map", "Consultando o mapa", "Consulte la carte", "Sieht auf die Karte", "Смотрит карту", "マップを確認中", "Consulta la mappa", "Sprawdza mapę"}},
    {"sswitching", {"Cambiando de personaje", "Switching characters", "Trocando de personagem", "Change de personnage", "Wechselt die Figur", "Меняет персонажа", "キャラクター切替中", "Cambia personaggio", "Zmienia postać"}},
    {"scutscene", {"Viendo una cinemática", "Watching a cutscene", "Assistindo a uma cena", "Regarde une cinématique", "Sieht eine Zwischensequenz", "Смотрит сцену", "ムービー視聴中", "Guarda una scena", "Ogląda scenę"}},
    {"smodmenu", {"En el menú de mods", "In the mods menu", "No menu de mods", "Menu des mods", "Im Mod-Menü", "В меню модов", "MODメニュー", "Nel menu mod", "W menu modów"}},
    {"smenu", {"En el menú", "In the menu", "No menu", "Dans le menu", "Im Menü", "В меню", "メニュー画面", "Nel menu", "W menu"}},
    {"sloading", {"Cargando partida", "Loading game", "Carregando o jogo", "Chargement du jeu", "Spiel wird geladen", "Загрузка игры", "ロード中", "Caricamento", "Wczytywanie gry"}},
    {"sunknown", {"En Vice City", "In Vice City", "Em Vice City", "À Vice City", "In Vice City", "В Вайс-Сити", "バイスシティ", "A Vice City", "W Vice City"}},
    {"sprivate", {"En Vice City", "In Vice City", "Em Vice City", "À Vice City", "In Vice City", "В Вайс-Сити", "バイスシティ", "A Vice City", "W Vice City"}},
    {"sthousandsseparator", {",", ",", ".", " ", ".", " ", ",", ".", " "}},
};
inline constexpr Words wordCar{"Auto", "Car", "Carro", "Voiture", "Auto", "Авто", "車", "Auto", "Samochód"};
inline constexpr Words wordMotorcycle{"Moto", "Motorcycle", "Moto", "Moto", "Motorrad", "Мотоцикл", "バイク", "Moto", "Motocykl"};
inline constexpr Words wordBoat{"Barco", "Boat", "Barco", "Bateau", "Boot", "Лодка", "ボート", "Barca", "Łódź"};
inline constexpr Words wordHelicopter{"Helicóptero", "Helicopter", "Helicóptero", "Hélicoptère", "Helikopter", "Вертолёт", "ヘリ", "Elicottero", "Helikopter"};
inline constexpr Words wordPlane{"Avión", "Plane", "Avião", "Avion", "Flugzeug", "Самолёт", "飛行機", "Aereo", "Samolot"};
inline constexpr Words wordBicycle{"Bicicleta", "Bicycle", "Bicicleta", "Vélo", "Fahrrad", "Велосипед", "自転車", "Bicicletta", "Rower"};
inline constexpr Words wordVehicle{"Vehículo", "Vehicle", "Veículo", "Véhicule", "Fahrzeug", "Транспорт", "乗り物", "Veicolo", "Pojazd"};
inline constexpr Words wordClear{"Despejado", "Clear", "Limpo", "Dégagé", "Klar", "Ясно", "晴れ", "Sereno", "Bezchmurnie"};
inline constexpr Words wordCloudy{"Nublado", "Cloudy", "Nublado", "Nuageux", "Bewölkt", "Облачно", "曇り", "Nuvoloso", "Pochmurno"};
inline constexpr Words wordRain{"Lluvia", "Rain", "Chuva", "Pluie", "Regen", "Дождь", "雨", "Pioggia", "Deszcz"};
inline constexpr Words wordThunder{"Tormenta", "Thunderstorm", "Tempestade", "Orage", "Gewitter", "Гроза", "雷雨", "Temporale", "Burza"};
inline constexpr Words wordFog{"Niebla", "Fog", "Nevoeiro", "Brouillard", "Nebel", "Туман", "霧", "Nebbia", "Mgła"};
inline constexpr Words wordDriveMin{" min conduciendo", " min driving", " min dirigindo", " min au volant", " Min. Fahrt", " мин за рулём", " 分運転", " min alla guida", " min jazdy"};
inline constexpr Words wordEquipped{"Arma equipada", "Weapon equipped", "Arma equipada", "Arme équipée", "Waffe ausgerüstet", "С оружием", "武器装備", "Arma equipaggiata", "Z bronią"};
inline constexpr Words wordUnarmed{"Sin arma", "Unarmed", "Desarmado", "Sans arme", "Unbewaffnet", "Без оружия", "武器なし", "Disarmato", "Bez broni"};
inline constexpr Words wordImmersive{"Recorriendo {zone}", "Roaming {zone}", "Percorrendo {zone}", "Parcourt {zone}", "Unterwegs in {zone}", "Путешествует по {zone}", "{zone}を巡る", "In giro per {zone}", "Przemierza {zone}"};
inline constexpr Words wordPlaying{"En partida", "In game", "Em jogo", "En jeu", "Im Spiel", "В игре", "プレイ中", "In gioco", "W grze"};
inline constexpr Words wordExpanded{"Ampliado", "Expanded", "Ampliado", "Étendu", "Erweitert", "Расширенно", "拡張", "Esteso", "Rozszerzony"};
inline constexpr Words wordMove{"Mover", "Move", "Mover", "Déplacer", "Wählen", "Выбор", "移動", "Sposta", "Wybierz"};
inline constexpr Words wordChange{"Cambiar", "Change", "Alterar", "Modifier", "Ändern", "Изменить", "変更", "Cambia", "Zmień"};
inline constexpr Words wordBack{"Volver", "Back", "Voltar", "Retour", "Zurück", "Назад", "戻る", "Indietro", "Wstecz"};
inline constexpr Words wordCancel{"Cancelar", "Cancel", "Cancelar", "Annuler", "Abbrechen", "Отмена", "取消", "Annulla", "Anuluj"};
}
