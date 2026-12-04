#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>

#include <algorithm>
#include <cctype>
#include <csignal>
#include <cstdlib>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static const char* kFontFile      = "/usr/share/fonts/Inter_24pt-Medium.ttf";
static const char* kNotoFontFile  = "/usr/share/fonts/NotoSans.ttf";
static const char* kCjkFontFile   = "/usr/share/fonts/NotoSansSC.ttf";
static const char* kLangFile      = "/etc/player-flags/language";
static const char* kThemeFile     = "/etc/player-flags/theme_color";
static const char* kAppsFiles[]   = {"/usr/share/puppy/apps.puppy", "/home/player/apps.puppy"};
static const char* kPuppyFiles[]   = {"/home/player/.local/share/applications"};
//static const char* kLaunchFile    = "/dev/shm/launch";
static const char* kStateFile     = "/dev/shm/launcher_state";
static const char* kAutoStartFile = "/home/player/autolaunch";

constexpr int kScreenW              = 640;
constexpr int kScreenH              = 480;

constexpr int kTopBarH              = 46;
constexpr int kBottomBarH           = 78;

constexpr int kCellWidth            = 184;
constexpr int kCellHeight           = 122;
constexpr int kGap                  = 16;
constexpr int kPitchX               = kCellWidth  + kGap;
constexpr int kPitchY               = kCellHeight + kGap;

// Screen position of the currently selected entry (3x2 grid fits cleanly).
constexpr int kSelX                 = 28;
constexpr int kSelY                 = kTopBarH + 18;

constexpr int kTextMargin           = 16;
constexpr int kBorder               = 3;

constexpr Uint32 kIdleCheckMs       = 60000;
constexpr Uint32 kRepeatDelayMs     = 240;  // snappy hold-to-repeat
constexpr Uint32 kRepeatRateMs      = 45;
constexpr Uint32 kInputPollMs       = 10;   // see waitEvent()
constexpr int kStickPress           = 16000;
constexpr int kStickRelease         = 8000;
constexpr size_t kMaxCachedIcons    = 48;   // ~1.5 MB VRAM cap for R36S
constexpr size_t kMaxCachedTexts    = 128;
constexpr int kPageJump             = 5;

constexpr SDL_Color kWhite   {245, 246, 250, 255}; // #F5F6FA
constexpr SDL_Color kGrey    {168, 173, 186, 255}; // #A8ADBA
constexpr SDL_Color kBlack   {15,  16,  20,  255}; // #0F1014
constexpr SDL_Color kYellow  {255, 205, 60,  255}; // #FFCD3C
constexpr SDL_Color kGreen   {76,  217, 115, 255}; // #4CD973
constexpr SDL_Color kTile    {42,  44,  54,  255}; // #2A2C36
constexpr SDL_Color kSurface {35,  37,  45,  255}; // #23252D
constexpr SDL_Color kClear   {22,  23,  28,  255}; // #16171C

// String helper functions
constexpr SDL_Color kPurple  {179, 136, 255, 255}; // #B388FF
constexpr SDL_Color kBlue    {77,  166, 255, 255}; // #4DA6FF
constexpr SDL_Color kRed     {255, 92,  108, 255}; // #FF5C6C

// String helper functions
static std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace((unsigned char)s[a])) ++a;
    while (b > a && std::isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

static std::string upper(std::string s) {
    for (auto& c : s) c = (char)std::toupper((unsigned char)c);
    return s;
}

static std::string lower(std::string s) {
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

static SDL_Color readSavedAccentColor() {
    std::ifstream in(kThemeFile);
    std::string key;
    if (in && (in >> key)) {
        key = lower(trim(key));
        if (key == "white")  return kWhite;
        if (key == "purple") return kPurple;
        if (key == "blue")   return kBlue;
        if (key == "green")  return kGreen;
        if (key == "red")    return kRed;
    }
    return kYellow;
}

static std::string readSavedLanguage() {
    std::ifstream in(kLangFile);
    std::string code;
    if (in && (in >> code)) {
        code = lower(trim(code));
        if (code == "zh" || code == "es" || code == "en" || code == "fr" || code == "pt" ||
            code == "ru" || code == "id" || code == "de" || code == "ja" || code == "sw") {
            return code;
        }
    }
    return "en";
}

static const char* fontForLanguage(const std::string& lang) {
    std::error_code ec;
    if ((lang == "zh" || lang == "ja") && fs::exists(kCjkFontFile, ec)) return kCjkFontFile;
    if (lang == "ru" && fs::exists(kNotoFontFile, ec)) return kNotoFontFile;
    if (fs::exists(kFontFile, ec)) return kFontFile;
    if (fs::exists(kNotoFontFile, ec)) return kNotoFontFile;
    return kFontFile;
}

static std::string translateBuiltIn(const std::string& lang, const std::string& text) {
    if (lang == "en" || text.empty()) return text;

    // Map of English built-in UI/apps.puppy strings -> {zh, es, fr, pt, ru, id, de, ja, sw}
    struct TrRow {
        const char* en;
        const char* tr[9]; // 0:zh, 1:es, 2:fr, 3:pt, 4:ru, 5:id, 6:de, 7:ja, 8:sw
    };
    static const TrRow table[] = {
        {"autolaunch", {u8"自动启动", u8"autoinicio", u8"démarrage auto", u8"autoinício", u8"автозапуск", u8"otomatis", u8"Autostart", u8"自動起動", u8"anzisha kiotomatiki"}},
        {"Applications", {u8"应用程序", u8"Aplicaciones", u8"Applications", u8"Aplicativos", u8"Приложения", u8"Aplikasi", u8"Anwendungen", u8"アプリ", u8"Programu"}},
        {"System", {u8"系统", u8"Sistema", u8"Système", u8"Sistema", u8"Система", u8"Sistem", u8"System", u8"システム", u8"Mfumo"}},
        {"Terminal", {u8"终端", u8"Terminal", u8"Terminal", u8"Terminal", u8"Терминал", u8"Terminal", u8"Terminal", u8"ターミナル", u8"Kituo"}},
        {"Emulators/Frontends", {u8"模拟器/前端", u8"Emuladores/Interfaces", u8"Émulateurs/Interfaces", u8"Emuladores/Interfaces", u8"Эмуляторы/Оболочки", u8"Emulator/Antarmuka", u8"Emulatoren/Frontends", u8"エミュレータ", u8"Viigaji"}},
        {"Games", {u8"游戏", u8"Juegos", u8"Jeux", u8"Jogos", u8"Игры", u8"Permainan", u8"Spiele", u8"ゲーム", u8"Michezo"}},
        {"Reboot", {u8"重启", u8"Reiniciar", u8"Redémarrer", u8"Reiniciar", u8"Перезагрузка", u8"Mulai Ulang", u8"Neustart", u8"再起動", u8"Washa Upya"}},
        {"Reboot the device", {u8"重启设备", u8"Reiniciar el dispositivo", u8"Redémarrer l'appareil", u8"Reiniciar o dispositivo", u8"Перезагрузить устройство", u8"Mulai ulang perangkat", u8"Gerät neu starten", u8"デバイスを再起動", u8"Washa upya kifaa"}},
        {"Power Off", {u8"关机", u8"Apagar", u8"Éteindre", u8"Desligar", u8"Выключить", u8"Matikan", u8"Ausschalten", u8"電源オフ", u8"Zima"}},
        {"Power off the device", {u8"关闭设备电源", u8"Apagar el dispositivo", u8"Éteindre l'appareil", u8"Desligar o dispositivo", u8"Выключить устройство", u8"Matikan perangkat", u8"Gerät ausschalten", u8"デバイスの電源を切る", u8"Zima kifaa"}},
        {"Eject TF-2", {u8"弹出 TF-2", u8"Expulsar TF-2", u8"Éjecter TF-2", u8"Ejetar TF-2", u8"Извлечь TF-2", u8"Keluarkan TF-2", u8"TF-2 auswerfen", u8"TF-2 を取り出す", u8"Toa TF-2"}},
        {"Eject the microSD card in the TF-2 slot.", {u8"弹出 TF-2 插槽中的 microSD 卡。", u8"Expulsar la tarjeta microSD de la ranura TF-2.", u8"Éjecter la carte microSD dans l'emplacement TF-2.", u8"Ejetar o cartão microSD do slot TF-2.", u8"Извлечь карту microSD из слота TF-2.", u8"Keluarkan kartu microSD di slot TF-2.", u8"microSD-Karte aus TF-2 auswerfen.", u8"TF-2 スロットの microSD カードを取り出します。", u8"Toa kadi ya microSD kwenye nafasi ya TF-2."}},
        {"System Settings", {u8"系统设置", u8"Ajustes del Sistema", u8"Paramètres Système", u8"Configurações do Sistema", u8"Настройки системы", u8"Pengaturan Sistem", u8"Systemeinstellungen", u8"システム設定", u8"Mipangilio ya Mfumo"}},
        {"Modify your system's settings", {u8"修改系统设置", u8"Modificar los ajustes del sistema", u8"Modifier les paramètres du système", u8"Modificar as configurações do sistema", u8"Изменить настройки системы", u8"Ubah pengaturan sistem", u8"Systemeinstellungen ändern", u8"システム設定を変更", u8"Badilisha mipangilio ya mfumo"}},
        {"Resize Home", {u8"调整 Home 大小", u8"Redimensionar Home", u8"Redimensionner Home", u8"Redimensionar Home", u8"Размер Home", u8"Ubah Ukuran Home", u8"Home vergrößern", u8"Home を拡張", u8"Panua Home"}},
        {"Resize your HOME partition", {u8"调整 HOME 分区大小", u8"Redimensionar tu partición HOME", u8"Redimensionner votre partition HOME", u8"Redimensionar a partição HOME", u8"Изменить размер раздела HOME", u8"Ubah ukuran partisi HOME", u8"HOME-Partition vergrößern", u8"HOME パーティションのサイズ変更", u8"Panua sehemu ya HOME"}},
        {"User Guide", {u8"用户指南", u8"Guía de Usuario", u8"Guide d'utilisation", u8"Guia do Usuário", u8"Руководство", u8"Panduan Pengguna", u8"Benutzerhandbuch", u8"ユーザーガイド", u8"Mwongozo"}},
        {"Learn how to use goodluckOS", {u8"了解如何使用 goodluckOS", u8"Aprende a usar goodluckOS", u8"Apprenez à utiliser goodluckOS", u8"Aprenda a usar o goodluckOS", u8"Узнайте, как пользоваться goodluckOS", u8"Pelajari cara menggunakan goodluckOS", u8"Lernen Sie goodluckOS kennen", u8"goodluckOS の使い方を学ぶ", u8"Jifunze jinsi ya kutumia goodluckOS"}},
        {"Credits", {u8"制作人员", u8"Créditos", u8"Crédits", u8"Créditos", u8"Авторы", u8"Kredit", u8"Mitwirkende", u8"クレジット", u8"Shukrani"}},
        {"Learn about the people who made goodluckOS", {u8"了解制作 goodluckOS 的团队", u8"Conoce a quienes crearon goodluckOS", u8"Découvrez les créateurs de goodluckOS", u8"Conheça quem criou o goodluckOS", u8"Узнайте о создателях goodluckOS", u8"Kenali pembuat goodluckOS", u8"Erfahren Sie mehr über die Macher von goodluckOS", u8"goodluckOS の制作者について", u8"Jua waliotengeneza goodluckOS"}},
        {"Last App Log", {u8"上次应用日志", u8"Registro Última App", u8"Journal Dernière App", u8"Log do Último App", u8"Лог последнего ПО", u8"Log Aplikasi Terakhir", u8"Letztes App-Protokoll", u8"前回のアプリログ", u8"Kumbukumbu ya Mwisho"}},
        {"View the console logs of the last app", {u8"查看上一个应用的控制台日志", u8"Ver los registros de la última aplicación", u8"Voir les journaux de la dernière application", u8"Ver os logs do último aplicativo", u8"Посмотреть логи последнего приложения", u8"Lihat log konsol aplikasi terakhir", u8"Konsolenprotokoll der letzten App anzeigen", u8"前回のアプリのログを表示", u8"Tazama kumbukumbu za programu iliyopita"}},
        {"Process Viewer", {u8"进程查看器", u8"Visor de Procesos", u8"Moniteur de Processus", u8"Visualizador de Processos", u8"Диспетчер задач", u8"Penampil Proses", u8"Prozessanzeige", u8"プロセスビューア", u8"Mtazamaji wa Michakato"}},
        {"View the running processes with Top", {u8"使用 Top 查看运行中的进程", u8"Ver los procesos en ejecución con Top", u8"Voir les processus en cours avec Top", u8"Ver os processos em execução com Top", u8"Просмотр запущенных процессов в Top", u8"Lihat proses yang berjalan dengan Top", u8"Laufende Prozesse mit Top anzeigen", u8"Top で実行中のプロセスを表示", u8"Tazama michakato inayoendelea na Top"}},
        {"AlsaMixer", {u8"AlsaMixer 混音器", u8"AlsaMixer", u8"AlsaMixer", u8"AlsaMixer", u8"AlsaMixer", u8"AlsaMixer", u8"AlsaMixer", u8"AlsaMixer", u8"AlsaMixer"}},
        {"View and Modify your sound settings", {u8"查看并修改音频设置", u8"Ver y modificar tus ajustes de sonido", u8"Voir et modifier vos paramètres audio", u8"Ver e modificar configurações de som", u8"Просмотр и настройка звука", u8"Lihat dan ubah pengaturan suara", u8"Toneinstellungen anzeigen und ändern", u8"サウンド設定を表示・変更", u8"Tazama na ubadilishe sauti"}},
        {"Dmesg", {u8"Dmesg 内核日志", u8"Dmesg", u8"Dmesg", u8"Dmesg", u8"Dmesg", u8"Dmesg", u8"Dmesg", u8"Dmesg", u8"Dmesg"}},
        {"View kernel logs", {u8"查看内核日志", u8"Ver registros del kernel", u8"Voir les journaux du noyau", u8"Ver logs do kernel", u8"Просмотр логов ядра", u8"Lihat log kernel", u8"Kernel-Protokolle anzeigen", u8"カーネルログを表示", u8"Tazama kumbukumbu za kiini"}},
        {"Lsblk", {u8"Lsblk 存储卷", u8"Lsblk", u8"Lsblk", u8"Lsblk", u8"Lsblk", u8"Lsblk", u8"Lsblk", u8"Lsblk", u8"Lsblk"}},
        {"View connected storage volumes", {u8"查看已连接的存储卷", u8"Ver volúmenes de almacenamiento conectados", u8"Voir les volumes de stockage connectés", u8"Ver volumes de armazenamento conectados", u8"Просмотр подключенных накопителей", u8"Lihat volume penyimpanan terhubung", u8"Verbundene Speichergeräte anzeigen", u8"接続されたストレージを表示", u8"Tazama hifadhi zilizounganishwa"}},
        {"A frontend for emulators, game engines and media players", {u8"模拟器、游戏引擎和媒体播放器的前端", u8"Una interfaz para emuladores, motores y reproductores", u8"Une interface pour émulateurs, moteurs et lecteurs", u8"Interface para emuladores, motores de jogo e mídia", u8"Оболочка для эмуляторов, движков и плееров", u8"Antarmuka untuk emulator, mesin gim, dan pemutar media", u8"Frontend für Emulatoren, Engines und Mediaplayer", u8"エミュレータやゲームエンジンのフロントエンド", u8"Kiolesura cha viigaji na vicheza media"}},
        {"It's Doom.", {u8"这就是毁灭战士 (Doom)。", u8"Es Doom.", u8"C'est Doom.", u8"É Doom.", u8"Это Doom.", u8"Ini Doom.", u8"Es ist Doom.", u8"Doom です。", u8"Ni Doom."}},
        {"[A] Open  [L/R] ±5  [X] Category  [Y] Auto  [SELECT] Settings", {u8"[A] 打开  [L/R] ±5  [X] 分类  [Y] 自动  [SELECT] 设置", u8"[A] Abrir  [L/R] ±5  [X] Cat.  [Y] Auto  [SELECT] Ajustes", u8"[A] Ouvrir  [L/R] ±5  [X] Cat.  [Y] Auto  [SELECT] Config", u8"[A] Abrir  [L/R] ±5  [X] Cat.  [Y] Auto  [SELECT] Config", u8"[A] Открыть  [L/R] ±5  [X] Кат.  [Y] Авто  [SELECT] Настр.", u8"[A] Buka  [L/R] ±5  [X] Kat.  [Y] Auto  [SELECT] Setelan", u8"[A] Öffnen  [L/R] ±5  [X] Kat.  [Y] Auto  [SELECT] Setup", u8"[A] 開く  [L/R] ±5  [X] カテゴリ  [Y] 自動  [SELECT] 設定", u8"[A] Fungua  [L/R] ±5  [X] Kategoria  [Y] Auto  [SELECT] Mipangilio"}}
    };

    int idx = -1;
    if (lang == "zh") idx = 0;
    else if (lang == "es") idx = 1;
    else if (lang == "fr") idx = 2;
    else if (lang == "pt") idx = 3;
    else if (lang == "ru") idx = 4;
    else if (lang == "id") idx = 5;
    else if (lang == "de") idx = 6;
    else if (lang == "ja") idx = 7;
    else if (lang == "sw") idx = 8;
    if (idx < 0) return text;

    for (const auto& row : table) {
        if (text == row.en) return row.tr[idx];
    }
    return text;
}

// Converts semicolon-separated-list to an vector:
// "a;b;c;" -> {"a","b","c"}
static std::vector<std::string> splitList(const std::string& s) {
    std::vector<std::string> out;
    size_t start = 0;
    while (start <= s.size()) {
        size_t end = s.find(';', start);
        if (end == std::string::npos) end = s.size();
        std::string item = trim(s.substr(start, end - start));
        if (!item.empty()) out.push_back(item);
        start = end + 1;
    }
    return out;
}

// Single-quote a string for safe use in a shell command line.
static std::string shellQuote(const std::string& s) {
    std::string out = "'";
    for (char c : s) {
        if (c == '\'') out += "'\\''";
        else out += c;
    }
    out += "'";
    return out;
}

class TextCache {
public:
    struct CachedText {
        SDL_Texture* tex = nullptr;
        int w = 0, h = 0;
    };

    explicit TextCache(SDL_Renderer* r) : renderer(r) {}

    ~TextCache() {
        for (auto& [k, slot] : slots) {
            if (slot.item.tex) SDL_DestroyTexture(slot.item.tex);
        }
    }

    TextCache(const TextCache&) = delete;
    TextCache& operator=(const TextCache&) = delete;

    void draw(TTF_Font* font, const std::string& text, int x, int y, SDL_Color color, int maxW = 0, int wrapW = 0) {
        if (!font || text.empty()) return;
        CachedText item = get(font, text, color, wrapW);
        if (!item.tex) return;
        int w = (maxW > 0 && wrapW == 0) ? std::min(item.w, maxW) : item.w;
        SDL_Rect src{0, 0, w, item.h};
        SDL_Rect dst{x, y, w, item.h};
        SDL_RenderCopy(renderer, item.tex, &src, &dst);
    }

    int height(TTF_Font* font, const std::string& text, SDL_Color color, int wrapW = 0) {
        if (!font || text.empty()) return 0;
        return get(font, text, color, wrapW).h;
    }

    int width(TTF_Font* font, const std::string& text, SDL_Color color) {
        if (!font || text.empty()) return 0;
        return get(font, text, color, 0).w;
    }

private:
    struct Key {
        TTF_Font* font;
        uint32_t rgba;
        int wrapW;
        std::string text;

        bool operator<(const Key& o) const {
            if (font != o.font) return font < o.font;
            if (rgba != o.rgba) return rgba < o.rgba;
            if (wrapW != o.wrapW) return wrapW < o.wrapW;
            return text < o.text;
        }
    };

    struct Slot {
        CachedText item;
        uint64_t lastUsed = 0;
    };

    SDL_Renderer* renderer;
    std::map<Key, Slot> slots;
    uint64_t clock = 0;

    static uint32_t packColor(SDL_Color c) {
        return ((uint32_t)c.r << 24) | ((uint32_t)c.g << 16) | ((uint32_t)c.b << 8) | c.a;
    }

    CachedText get(TTF_Font* font, const std::string& text, SDL_Color color, int wrapW) {
        Key k{font, packColor(color), wrapW, text};
        auto it = slots.find(k);
        if (it != slots.end()) {
            it->second.lastUsed = ++clock;
            return it->second.item;
        }

        if (slots.size() >= kMaxCachedTexts) evictOldest();

        CachedText item;
        SDL_Surface* s = (wrapW > 0)
            ? TTF_RenderUTF8_Blended_Wrapped(font, text.c_str(), color, wrapW)
            : TTF_RenderUTF8_Blended(font, text.c_str(), color);
        if (s) {
            item.tex = SDL_CreateTextureFromSurface(renderer, s);
            if (item.tex) {
                SDL_SetTextureBlendMode(item.tex, SDL_BLENDMODE_BLEND);
                item.w = s->w;
                item.h = s->h;
            }
            SDL_FreeSurface(s);
        }

        slots[std::move(k)] = Slot{item, ++clock};
        return item;
    }

    void evictOldest() {
        auto oldest = slots.begin();
        for (auto it = slots.begin(); it != slots.end(); ++it) {
            if (it->second.lastUsed < oldest->second.lastUsed) oldest = it;
        }
        if (oldest->second.item.tex) SDL_DestroyTexture(oldest->second.item.tex);
        slots.erase(oldest);
    }
};

static int textWidth(TTF_Font* font, const std::string& text) {
    int w = 0, h = 0;
    if (font && !text.empty()) TTF_SizeUTF8(font, text.c_str(), &w, &h);
    return w;
}

class IconCache {
public:
    struct Icon {
        SDL_Texture* tex = nullptr;
        int w = 0, h = 0;
    };

    IconCache(SDL_Renderer* r, const std::string& fallbackPath) : renderer(r) {
        fallback = load(fallbackPath);
        if (!fallback.tex) std::cerr << "Warning: missing fallback icon: " << fallbackPath << "\n";
    }

    ~IconCache() {
        for (auto& [path, slot] : slots) if (slot.icon.tex) SDL_DestroyTexture(slot.icon.tex);
        if (fallback.tex) SDL_DestroyTexture(fallback.tex);
    }

    IconCache(const IconCache&) = delete;
    IconCache& operator=(const IconCache&) = delete;

    Icon get(const std::string& path) {
        if (path.empty()) return fallback;

        auto it = slots.find(path);
        if (it != slots.end()) {
            it->second.lastUsed = ++clock;
            return it->second.icon.tex ? it->second.icon : fallback;
        }

        if (slots.size() >= kMaxCachedIcons) evictOldest();

        Slot slot;
        slot.icon = load(path);
        slot.lastUsed = ++clock;
        slots[path] = slot;
        return slot.icon.tex ? slot.icon : fallback;
    }

private:
    struct Slot {
        Icon icon;
        uint64_t lastUsed = 0;
    };

    SDL_Renderer* renderer;
    Icon fallback;
    std::map<std::string, Slot> slots;
    uint64_t clock = 0;

    Icon load(const std::string& path) {
        Icon icon;
        SDL_Surface* loaded = IMG_Load(path.c_str());
        if (!loaded) return icon;
        SDL_Surface* src = SDL_ConvertSurfaceFormat(loaded, SDL_PIXELFORMAT_RGBA32, 0);
        SDL_FreeSurface(loaded);
        if (!src) return icon;

        SDL_Surface* result = src;

        if (src->w > kCellWidth || src->h > kCellHeight) {
            // Scale and crop so icons cover the cell if they're too large.
            float scale = std::max((float)kCellWidth / src->w, (float)kCellHeight / src->h);
            SDL_Rect crop;
            crop.w = std::min(src->w, (int)std::lround(kCellWidth  / scale));
            crop.h = std::min(src->h, (int)std::lround(kCellHeight / scale));
            crop.x = (src->w - crop.w) / 2;
            crop.y = (src->h - crop.h) / 2;

            SDL_Surface* out = SDL_CreateRGBSurfaceWithFormat(0, kCellWidth, kCellHeight, 32, SDL_PIXELFORMAT_RGBA32);
            if (!out) { SDL_FreeSurface(src); return icon; }

            SDL_SetSurfaceBlendMode(src, SDL_BLENDMODE_NONE);
            SDL_SoftStretchLinear(src, &crop, out, nullptr);
            SDL_FreeSurface(src);
            result = out;
        }

        icon.w = result->w;
        icon.h = result->h;
        icon.tex = SDL_CreateTextureFromSurface(renderer, result);
        SDL_FreeSurface(result);
        if (icon.tex) SDL_SetTextureBlendMode(icon.tex, SDL_BLENDMODE_BLEND);
        return icon;
    }

    void evictOldest() {
        auto oldest = slots.begin();
        for (auto it = slots.begin(); it != slots.end(); ++it)
            if (it->second.lastUsed < oldest->second.lastUsed) oldest = it;
        if (oldest->second.icon.tex) SDL_DestroyTexture(oldest->second.icon.tex);
        slots.erase(oldest);
    }
};

struct Entry {
    std::string category;
    std::string name;
    std::string description;
    std::string displayCategory;
    std::string displayName;
    std::string displayDescription;
    bool terminal;
    std::string command;
    std::string iconPath;

    void render(SDL_Renderer* r, IconCache& icons, TextCache& texts, TTF_Font* badgeFont, TTF_Font* cardFont, int x, int y, bool selected, bool autostart, const std::string& autostartLabel, SDL_Color accent) const {
        SDL_Rect cell{x, y, kCellWidth, kCellHeight};
        SDL_SetRenderDrawColor(r, kTile.r, kTile.g, kTile.b, kTile.a);
        SDL_RenderFillRect(r, &cell);

        const int labelBarH = 26;
        const int iconAreaH = kCellHeight - labelBarH;
        IconCache::Icon icon = icons.get(iconPath);
        if (icon.tex) {
            int dw = icon.w;
            int dh = icon.h;
            if (dh > iconAreaH - 6) {
                float s = (float)(iconAreaH - 6) / dh;
                dh = iconAreaH - 6;
                dw = (int)(dw * s);
            }
            if (dw > kCellWidth - 12) {
                float s = (float)(kCellWidth - 12) / dw;
                dw = kCellWidth - 12;
                dh = (int)(dh * s);
            }
            SDL_Rect dst{x + (kCellWidth - dw) / 2, y + (iconAreaH - dh) / 2, dw, dh};
            SDL_RenderCopy(r, icon.tex, nullptr, &dst);
        }

        // Compact bottom label strip inside each card for instant visual scanning
        SDL_Rect strip{x, y + iconAreaH, kCellWidth, labelBarH};
        SDL_SetRenderDrawColor(r, kSurface.r, kSurface.g, kSurface.b, 235);
        SDL_RenderFillRect(r, &strip);
        if (cardFont && !displayName.empty()) {
            texts.draw(cardFont, displayName, x + 8, y + iconAreaH + 4,
                       selected ? accent : kWhite, kCellWidth - 16);
        }

        if (selected) {
            SDL_SetRenderDrawColor(r, accent.r, accent.g, accent.b, accent.a);
            SDL_Rect strips[4] = {
                {x, y, kCellWidth, kBorder},                                // top
                {x, y + kCellHeight - kBorder, kCellWidth, kBorder},        // bottom
                {x, y, kBorder, kCellHeight},                               // left
                {x + kCellWidth - kBorder, y, kBorder, kCellHeight},        // right
            };
            SDL_RenderFillRects(r, strips, 4);
        }

        if (autostart && badgeFont) {
            const std::string& label = autostartLabel;
            const int padX = 6, padY = 2;
            int tw = texts.width(badgeFont, label, kBlack);
            int th = TTF_FontHeight(badgeFont);
            SDL_Rect badge{x + 4, y + 4, tw + padX * 2, th + padY * 2};
            SDL_SetRenderDrawColor(r, accent.r, accent.g, accent.b, accent.a);
            SDL_RenderFillRect(r, &badge);
            texts.draw(badgeFont, label, badge.x + padX, badge.y + padY, kBlack);
        }
    }
};

struct Category {
    std::string name;
    std::string displayName;
    std::vector<Entry> entries;
    int col = 0;
};

struct Model {
    std::vector<Category> categories;
    int row = 0;
    int& col() { return categories[row].col; }
    int  col() const { return categories[row].col; }
    int autoRow = -1, autoCol = -1;

    const Entry* selected() const {
        if (categories.empty()) return nullptr;
        const auto& entries = categories[row].entries;
        int c = categories[row].col;
        if (c < 0 || c >= (int)entries.size()) return nullptr;
        return &entries[c];
    }

    void move(int dx, int dy) {
        if (categories.empty()) return;
        row = std::clamp(row + dy, 0, (int)categories.size() - 1);
        Category& cat = categories[row];
        int last = std::max((int)cat.entries.size() - 1, 0);
        cat.col = std::clamp(cat.col + dx, 0, last);
    }

    bool isAutoStart(int r, int c) const { return r == autoRow && c == autoCol; }

    bool find(const std::string& category, const std::string& name, int& outRow, int& outCol) const {
        for (size_t r = 0; r < categories.size(); ++r) {
            if (categories[r].name != category) continue;
            for (size_t c = 0; c < categories[r].entries.size(); ++c) {
                if (categories[r].entries[c].name == name) {
                    outRow = (int)r;
                    outCol = (int)c;
                    return true;
                }
            }
        }
        return false;
    }
};

struct Archive {
    std::string name, description, command, defaultIcon;
    std::string displayName, displayDescription;
    std::vector<std::string> dirs, exts, iconDirs;
};

struct Record {
    bool isArchive = false;
    Entry entry;
    Archive archive;

    std::string key() const {
        return isArchive ? "A\x1f" + archive.name
                         : "E\x1f" + entry.category + "\x1f" + entry.name;
    }
};

static void upsert(std::vector<Record>& records, const Record& rec) {
    const std::string k = rec.key();
    for (auto& existing : records) {
        if (existing.key() == k) {
            existing = rec;
            return;
        }
    }
    records.push_back(rec);
}

static void parseAppsFile(const std::string& path, std::vector<Record>& records, const std::string& lang) {
    std::ifstream in(path);
    if (!in) return;

    std::string section;
    std::map<std::string, std::string> kv;
    const std::string langSuffix = "[" + upper(lang) + "]";

    auto get = [&](const char* key) {
        auto it = kv.find(key);
        return it == kv.end() ? std::string() : it->second;
    };

    auto getLocalized = [&](const char* key, const std::string& fallback) {
        auto it = kv.find(std::string(key) + langSuffix);
        if (it != kv.end() && !it->second.empty()) return it->second;
        return translateBuiltIn(lang, fallback);
    };

    auto flush = [&]() {
        if (section == "ENTRY") {
            Record rec;
            rec.entry.category           = get("CATEGORY").empty() ? "Applications" : get("CATEGORY");
            rec.entry.name               = get("NAME");
            rec.entry.description        = get("DESCRIPTION");
            rec.entry.displayCategory    = getLocalized("CATEGORY", rec.entry.category);
            rec.entry.displayName        = getLocalized("NAME", rec.entry.name);
            rec.entry.displayDescription = getLocalized("DESCRIPTION", rec.entry.description);
            rec.entry.terminal           = !get("TERMINAL").empty();
            rec.entry.command            = get("COMMAND");
            rec.entry.iconPath           = get("ICON");
            if (!rec.entry.name.empty() && !rec.entry.command.empty()) upsert(records, rec);
        } else if (section == "ARCHIVE") {
            Record rec;
            rec.isArchive = true;
            Archive& a = rec.archive;
            a.name               = get("NAME");
            a.description        = get("DESCRIPTION");
            a.displayName        = getLocalized("NAME", a.name);
            a.displayDescription = getLocalized("DESCRIPTION", a.description);
            a.command            = get("COMMAND");
            a.defaultIcon        = get("DEFAULT_ICON");
            a.dirs               = splitList(get("ENTRY_DIRECTORIES"));
            a.exts               = splitList(get("ENTRY_EXTENSIONS"));
            a.iconDirs           = splitList(get("ENTRY_ICONS_DIRECTORIES"));
            if (!a.name.empty() && !a.dirs.empty()) upsert(records, rec);
        }
        kv.clear();
    };

    std::string line;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#' || line[0] == ';') continue;

        if (line.front() == '[' && line.back() == ']') {
            flush();
            section = upper(trim(line.substr(1, line.size() - 2)));
            continue;
        }

        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        kv[upper(trim(line.substr(0, eq)))] = trim(line.substr(eq + 1));
    }
    flush();
}

static std::string buildArchiveCommand(const std::string& tmpl, const std::string& path) {
    const std::string quoted = shellQuote(path);
    if (tmpl.empty()) return quoted;

    std::string out = tmpl;
    bool replaced = false;
    size_t pos = 0;
    while ((pos = out.find("%s", pos)) != std::string::npos) {
        out.replace(pos, 2, quoted);
        pos += quoted.size();
        replaced = true;
    }
    if (!replaced) out += " " + quoted;
    return out;
}

static volatile sig_atomic_t g_reloadRequested = 0;
static void onSigUsr1(int) { g_reloadRequested = 1; }

static std::vector<std::string> expandExternalMounts(const std::vector<std::string>& dirs) {
    static const std::string kPrefix = "/media/external/";
    std::vector<std::string> out = dirs;
    std::error_code ec;
    for (const auto& d : dirs) {
        if (d.compare(0, kPrefix.size(), kPrefix) != 0) continue;
        std::string suffix = d.substr(kPrefix.size());
        for (fs::directory_iterator it("/media", ec), end; !ec && it != end; it.increment(ec)) {
            if (!it->is_directory(ec)) continue;
            std::string name = it->path().filename().string();
            if (name.compare(0, 9, "external-") != 0) continue;
            fs::path extra = it->path() / suffix;
            if (fs::is_directory(extra, ec)) out.push_back(extra.string());
        }
    }
    return out;
}

static std::string findArchiveIcon(const Archive& a, const std::string& stem) {
    static const char* kExts[] = {"png", "jpg", "jpeg"};
    for (const auto& dir : expandExternalMounts(a.iconDirs)) {
        for (const char* ext : kExts) {
            fs::path p = fs::path(dir) / (stem + "." + ext);
            std::error_code ec;
            if (fs::is_regular_file(p, ec)) return p.string();
        }
    }
    return a.defaultIcon;
}

static std::vector<Entry> expandArchive(const Archive& a) {
    std::vector<std::string> exts;
    for (auto e : a.exts) {
        if (!e.empty() && e[0] == '.') e.erase(0, 1);
        exts.push_back(lower(e));
    }

    std::vector<Entry> out;
    for (const auto& dir : expandExternalMounts(a.dirs)) {
        std::error_code ec;
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code ec2;
            if (!it->is_regular_file(ec2)) continue;

            const fs::path& p = it->path();
            if (p.filename().string().empty() || p.filename().string()[0] == '.') continue;

            std::string ext = lower(p.extension().string());
            if (!ext.empty()) ext.erase(0, 1);
            if (!exts.empty() && std::find(exts.begin(), exts.end(), ext) == exts.end()) continue;

            Entry e;
            e.category           = a.name;
            e.name               = p.stem().string();
            e.description        = a.description;
            e.displayCategory    = a.displayName;
            e.displayName        = e.name;
            e.displayDescription = a.displayDescription;
            e.command            = buildArchiveCommand(a.command, p.string());
            e.terminal           = false;
            e.iconPath           = findArchiveIcon(a, e.name);
            out.push_back(std::move(e));
        }
    }

    std::sort(out.begin(), out.end(), [](const Entry& l, const Entry& r) {
        return lower(l.name) < lower(r.name);
    });
    return out;
}

static void addToCategory(std::vector<Category>& cats, const Entry& e) {
    for (auto& c : cats) {
        if (c.name != e.category) continue;
        for (auto& existing : c.entries) {
            if (existing.name == e.name) { existing = e; return; }
        }
        c.entries.push_back(e);
        return;
    }
    cats.push_back({e.category, e.displayCategory, {e}});
}

static std::vector<Category> loadCatalog(const std::string& lang) {
    std::vector<Record> records;
    for (const char* path : kAppsFiles) parseAppsFile(path, records, lang);

    //parse individual .puppy files in ~/.local/share/applications
    for (const auto& path : kPuppyFiles) {
        std::error_code ec;
        if (!fs::exists(path, ec) || !fs::is_directory(path, ec)) continue;
        for (fs::directory_iterator it(path, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->path().extension() == ".puppy") {
                parseAppsFile(it->path().string(), records, lang);
            }
        }
    }

    std::vector<Category> cats;
    for (const auto& rec : records) {
        if (rec.isArchive) {
            for (const auto& e : expandArchive(rec.archive)) addToCategory(cats, e);
        } else {
            addToCategory(cats, rec.entry);
        }
    }
    return cats;
}

static void writeAutoStart(const Entry& e) {
    std::ofstream out(kAutoStartFile);
    if (out) out << "# " << e.category << "\t" << e.name << "\n" << e.command << "\n";
}

static void clearAutoStart() {
    std::error_code ec;
    fs::remove(kAutoStartFile, ec);
}

static bool readAutoStartId(std::string& category, std::string& name) {
    std::ifstream in(kAutoStartFile);
    std::string line;
    if (!in || !std::getline(in, line) || line.compare(0, 2, "# ") != 0) return false;
    size_t tab = line.find('\t', 2);
    if (tab == std::string::npos) return false;
    category = line.substr(2, tab - 2);
    name = line.substr(tab + 1);
    return true;
}

static void toggleAutoStart(Model& m) {
    const Entry* e = m.selected();
    if (!e) return;
    if (m.isAutoStart(m.row, m.col())) {
        clearAutoStart();
        m.autoRow = m.autoCol = -1;
    } else {
        writeAutoStart(*e);
        m.autoRow = m.row;
        m.autoCol = m.col();
    }
}

static void launch(const Model& m, const Entry& e) {
    // Save cursor position to file
    std::ofstream state(kStateFile);
    if (state) state << e.category << "\n" << e.name << "\n";

    std::ostringstream commandStream;
    commandStream << "doas appctl launch-application " << shellQuote(e.command);
    if (e.terminal) {
        commandStream << " 1";
    }
    commandStream << "\n";

    int exitCode = std::system(commandStream.str().c_str());
    (void)exitCode;
}

static void restoreCursor(Model& m) {
    std::ifstream in(kStateFile);
    std::string category, name;
    if (!in || !std::getline(in, category) || !std::getline(in, name)) return;
    int r, c;
    if (m.find(category, name, r, c)) { m.row = r; m.categories[r].col = c; }
}

// SDL_WaitEventTimeout() can't sleep until input arrives on KMSDRM (no WaitEventTimeout in the
// backend), so it polls every 1 ms. Polling every kInputPollMs keeps navigation instant and wakes
// the CPU 10x less while the launcher sits idle.
static bool waitEvent(SDL_Event* ev, int timeoutMs) {
    const Uint32 end = SDL_GetTicks() + timeoutMs;
    for (;;) {
        if (SDL_PollEvent(ev)) return true;
        const Sint32 left = (Sint32)(end - SDL_GetTicks());
        if (left <= 0) return false;
        SDL_Delay(std::min<Uint32>(left, kInputPollMs));
    }
}

struct BatteryInfo {
    int capacity = -1;
    bool charging = false;
    bool operator==(const BatteryInfo& o) const {
        return capacity == o.capacity && charging == o.charging;
    }
    bool operator!=(const BatteryInfo& o) const { return !(*this == o); }
};

static BatteryInfo readBattery() {
    static fs::path cachedBatPath;
    auto readFrom = [](const fs::path& dir, BatteryInfo& out) -> bool {
        std::ifstream capFile(dir / "capacity");
        int cap;
        if (!(capFile >> cap)) return false;
        out.capacity = std::clamp(cap, 0, 100);
        std::ifstream statusFile(dir / "status");
        std::string status;
        if (statusFile >> status) out.charging = (status == "Charging");
        return true;
    };

    BatteryInfo info;
    if (!cachedBatPath.empty() && readFrom(cachedBatPath, info)) {
        return info;
    }
    cachedBatPath.clear();

    std::error_code ec;
    for (fs::directory_iterator it("/sys/class/power_supply", ec), end; !ec && it != end; it.increment(ec)) {
        std::ifstream typeFile(it->path() / "type");
        std::string type;
        if (!(typeFile >> type) || type != "Battery") continue;
        if (readFrom(it->path(), info)) {
            cachedBatPath = it->path();
            return info;
        }
    }
    return info; // no battery
}

class Ui {
public:
    explicit Ui(const std::string& lang, SDL_Color accent)
        : lang_(lang),
          accent_(accent),
          autostartLabel_(translateBuiltIn(lang, "autolaunch")),
          hintsLabel_(translateBuiltIn(lang, "[A] Open  [L/R] ±5  [X] Category  [Y] Auto  [SELECT] Settings")) {
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");

        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
            std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
            return;
        }
        sdlUp = true;
        IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
        TTF_Init();

        window = SDL_CreateWindow("Puppy Launcher", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, kScreenW, kScreenH, 0);
        if (!window) { std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n"; return; }

        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!renderer) { std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << "\n"; return; }

        SDL_RenderSetLogicalSize(renderer, kScreenW, kScreenH);
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);

        const char* fontPath = fontForLanguage(lang_);
        uiFont    = TTF_OpenFont(fontPath, 16);
        titleFont = TTF_OpenFont(fontPath, 24);
        descFont  = TTF_OpenFont(fontPath, 14);
        badgeFont = TTF_OpenFont(fontPath, 12);
        if (!uiFont || !titleFont || !descFont || !badgeFont)
            std::cerr << "Warning: could not load font " << fontPath << "\n";

        icons = std::make_unique<IconCache>(renderer, "/usr/share/puppy/assets/fallback.png");
        texts = std::make_unique<TextCache>(renderer);
        ok_ = true;
    }

    ~Ui() {
        texts.reset();
        icons.reset();
        for (TTF_Font* f : {uiFont, titleFont, descFont, badgeFont}) if (f) TTF_CloseFont(f);
        if (renderer) SDL_DestroyRenderer(renderer);
        if (window) SDL_DestroyWindow(window);
        if (sdlUp) { TTF_Quit(); IMG_Quit(); SDL_Quit(); }
    }

    Ui(const Ui&) = delete;
    Ui& operator=(const Ui&) = delete;

    bool ok() const { return ok_; }
    void setAccentColor(SDL_Color accent) { accent_ = accent; }

    void render(const Model& m, const BatteryInfo& battery) {
        SDL_SetRenderDrawColor(renderer, kClear.r, kClear.g, kClear.b, kClear.a);
        SDL_RenderClear(renderer);

        // Render visible grid (3x2 cards, zero full-screen overlay PNG blend overhead)
        const int gridBottom = kScreenH - kBottomBarH;
        for (int r = 0; r < (int)m.categories.size(); ++r) {
            int y = kSelY + (r - m.row) * kPitchY;
            if (y >= gridBottom || y + kCellHeight <= kTopBarH) continue;

            const auto& entries = m.categories[r].entries;
            int rowCol = m.categories[r].col;
            int startCol = std::max(0, rowCol - 1);
            int endCol = std::min((int)entries.size() - 1, rowCol + 2);
            for (int c = startCol; c <= endCol; ++c) {
                int x = kSelX + (c - rowCol) * kPitchX;
                if (x >= kScreenW || x + kCellWidth <= 0) continue;
                entries[c].render(renderer, *icons, *texts, badgeFont, descFont, x, y,
                                  r == m.row && c == rowCol, m.isAutoStart(r, c), autostartLabel_, accent_);
            }
        }

        drawBars_(m, battery);
        SDL_RenderPresent(renderer);
    }

private:
    std::string lang_;
    SDL_Color accent_;
    std::string autostartLabel_;
    std::string hintsLabel_;
    bool sdlUp = false, ok_ = false;
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    TTF_Font *uiFont = nullptr, *titleFont = nullptr, *descFont = nullptr, *badgeFont = nullptr;
    std::unique_ptr<IconCache> icons;
    std::unique_ptr<TextCache> texts;

    void drawBars_(const Model& m, const BatteryInfo& battery) {
        // Top Bar
        SDL_Rect topBar{0, 0, kScreenW, kTopBarH};
        SDL_SetRenderDrawColor(renderer, kSurface.r, kSurface.g, kSurface.b, kSurface.a);
        SDL_RenderFillRect(renderer, &topBar);

        std::string batStr = (battery.capacity >= 0)
            ? (std::to_string(battery.capacity) + "%" + (battery.charging ? " +" : ""))
            : "AC";
        SDL_Color batColor = battery.charging ? kGreen
                           : (battery.capacity >= 0 && battery.capacity <= 15) ? kYellow : kWhite;
        int batTextW = texts->width(uiFont, batStr, batColor);
        int batPillW = batTextW + 16;
        int batPillX = kScreenW - kTextMargin - batPillW;
        SDL_Rect batPill{batPillX, 9, batPillW, 28};
        SDL_SetRenderDrawColor(renderer, kTile.r, kTile.g, kTile.b, kTile.a);
        SDL_RenderFillRect(renderer, &batPill);
        texts->draw(uiFont, batStr, batPillX + 8, 13, batColor);

        std::string countStr;
        int countW = 0;
        if (!m.categories.empty() && !m.categories[m.row].entries.empty()) {
            const Category& cat = m.categories[m.row];
            countStr = std::to_string(cat.col + 1) + "/" + std::to_string(cat.entries.size());
            countW = texts->width(uiFont, countStr, kGrey);
            texts->draw(uiFont, countStr, batPillX - 10 - countW, 13, kGrey);
        }

        // Category pills (scroll window starts at active category if needed)
        int pillsMaxX = batPillX - 18 - countW;
        int px = kTextMargin;
        int startCat = 0;
        // Ensure active category pill is always visible
        int testX = kTextMargin;
        for (int i = 0; i <= m.row && i < (int)m.categories.size(); ++i) {
            int pw = texts->width(uiFont, m.categories[i].displayName, kBlack) + 20;
            if (testX + pw > pillsMaxX) {
                startCat = i;
                testX = kTextMargin + pw + 6;
            } else {
                testX += pw + 6;
            }
        }
        for (int i = startCat; i < (int)m.categories.size(); ++i) {
            bool active = (i == m.row);
            SDL_Color fg = active ? kBlack : kGrey;
            int tw = texts->width(uiFont, m.categories[i].displayName, fg);
            int pw = tw + 20;
            if (px + pw > pillsMaxX) break;
            SDL_Rect pill{px, 9, pw, 28};
            SDL_SetRenderDrawColor(renderer, active ? accent_.r : kTile.r,
                                             active ? accent_.g : kTile.g,
                                             active ? accent_.b : kTile.b, 255);
            SDL_RenderFillRect(renderer, &pill);
            texts->draw(uiFont, m.categories[i].displayName, px + 10, 13, fg);
            px += pw + 6;
        }

        // Bottom Bar
        SDL_Rect bottomBar{0, kScreenH - kBottomBarH, kScreenW, kBottomBarH};
        SDL_SetRenderDrawColor(renderer, kSurface.r, kSurface.g, kSurface.b, kSurface.a);
        SDL_RenderFillRect(renderer, &bottomBar);
        SDL_SetRenderDrawColor(renderer, kTile.r, kTile.g, kTile.b, kTile.a);
        SDL_RenderDrawLine(renderer, 0, kScreenH - kBottomBarH, kScreenW, kScreenH - kBottomBarH);

        const int maxW = kScreenW - 2 * kTextMargin;
        const int yTop = kScreenH - kBottomBarH + 7;
        if (const Entry* e = m.selected()) {
            if (titleFont) {
                texts->draw(titleFont, e->displayName, kTextMargin, yTop, kWhite, maxW);
            }
            if (descFont && !e->displayDescription.empty()) {
                texts->draw(descFont, e->displayDescription, kTextMargin, yTop + 29, kGrey, maxW);
            }
        }
        if (badgeFont) {
            texts->draw(badgeFont, hintsLabel_, kTextMargin, kScreenH - 20, accent_, maxW);
        }
    }
};

enum class Action { None, Up, Down, Left, Right, PageLeft, PageRight, NextCategory, OpenSettings, Launch, ToggleAutoStart };

static Action actionFromKey(SDL_Keycode k) {
    switch (k) {
        case SDLK_UP:       return Action::Up;
        case SDLK_DOWN:     return Action::Down;
        case SDLK_LEFT:     return Action::Left;
        case SDLK_RIGHT:    return Action::Right;
        case SDLK_PAGEUP:   return Action::PageLeft;
        case SDLK_PAGEDOWN: return Action::PageRight;
        case SDLK_TAB:      return Action::NextCategory;
        case SDLK_ESCAPE:   return Action::OpenSettings;
        case SDLK_RETURN:   return Action::Launch;
        case SDLK_SPACE:    return Action::ToggleAutoStart;
        default:            return Action::None;
    }
}

static bool isDirection(Action a) {
    return a == Action::Up || a == Action::Down || a == Action::Left || a == Action::Right
        || a == Action::PageLeft || a == Action::PageRight;
}

static Action actionFromButton(Uint8 b) {
    switch (b) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP:       return Action::Up;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:     return Action::Down;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:     return Action::Left;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:    return Action::Right;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:  return Action::PageLeft;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return Action::PageRight;
        case SDL_CONTROLLER_BUTTON_X:             return Action::NextCategory;
        case SDL_CONTROLLER_BUTTON_BACK:          return Action::OpenSettings;
        case SDL_CONTROLLER_BUTTON_A:             return Action::Launch;
        case SDL_CONTROLLER_BUTTON_Y:             return Action::ToggleAutoStart;
        default:                                  return Action::None;
    }
}

// Maps the left stick onto the same Up/Down/Left/Right actions as the d-pad. `current` is the
// direction the stick is already holding (or None). A held direction is kept until the stick falls
// back towards centre, and only changes on a deliberate push, so a stick that wobbles sideways while
// springing back doesn't produce a stray move.
static Action actionFromStick(int x, int y, Action current) {
    int ax = std::abs(x), ay = std::abs(y);
    Action dir = ax >= ay ? (x < 0 ? Action::Left : Action::Right)
                          : (y < 0 ? Action::Up   : Action::Down);
    int pushed = std::max(ax, ay);
    if (isDirection(current)) {
        if (dir != current && pushed >= kStickPress) return dir;
        int along = current == Action::Left  ? -x
                  : current == Action::Right ?  x
                  : current == Action::Up    ? -y : y;
        return along >= kStickRelease ? current : Action::None;
    }
    return pushed >= kStickPress ? dir : Action::None;
}

int main() {
    std::signal(SIGUSR1, onSigUsr1);

    std::string lang = readSavedLanguage();

    Model model;
    model.categories = loadCatalog(lang);
    if (model.categories.empty()) {
        std::cerr << "No entries found in apps.puppy files!\n";
        return 1;
    }

    restoreCursor(model);
    {
        std::string cat, name;
        if (readAutoStartId(cat, name)) model.find(cat, name, model.autoRow, model.autoCol);
    }

    Ui ui(lang, readSavedAccentColor());
    if (!ui.ok()) return 1;

    SDL_GameController* pad = nullptr;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) { pad = SDL_GameControllerOpen(i); break; }
    }

    bool running = true;
    bool dirty = true;
    BatteryInfo shownBattery;
    Uint32 lastActivity = SDL_GetTicks();
    Action held = Action::None;
    Uint32 nextRepeat = 0;
    int stickX = 0, stickY = 0;
    Action stickDir = Action::None;

    while (running) {
        if (dirty) {
            shownBattery = readBattery();
            ui.render(model, shownBattery);
            dirty = false;
        }

        Uint32 now = SDL_GetTicks();
        Uint32 elapsed = now - lastActivity;
        int timeout = elapsed >= kIdleCheckMs ? 0 : (int)(kIdleCheckMs - elapsed);
        timeout = std::min(timeout, 500);
        if (held != Action::None)
            timeout = std::min(timeout, (int)std::max<Sint32>(0, (Sint32)(nextRepeat - now)));

        SDL_Event ev;
        if (!waitEvent(&ev, timeout)) {
            if (g_reloadRequested) {
                g_reloadRequested = 0;
                std::string curCat, curName;
                if (const Entry* e = model.selected()) {
                    curCat = e->category;
                    curName = e->name;
                }
                lang = readSavedLanguage();
                ui.setAccentColor(readSavedAccentColor());
                auto newCats = loadCatalog(lang);
                if (!newCats.empty()) {
                    model.categories = std::move(newCats);
                    model.row = 0;
                    model.autoRow = model.autoCol = -1;
                    int r, c;
                    if (!curCat.empty() && model.find(curCat, curName, r, c)) {
                        model.row = r;
                        model.categories[r].col = c;
                    }
                    std::string aCat, aName;
                    if (readAutoStartId(aCat, aName)) model.find(aCat, aName, model.autoRow, model.autoCol);
                    dirty = true;
                }
                continue;
            }
            now = SDL_GetTicks();
            if (held != Action::None && (Sint32)(now - nextRepeat) >= 0) {
                ev.type = SDL_USEREVENT;
                nextRepeat = now + kRepeatRateMs;
            } else {
                lastActivity = now;
                if (readBattery() != shownBattery) dirty = true;
                continue;
            }
        }

        do {
            Action action = Action::None;
            switch (ev.type) {
                case SDL_QUIT:
                    running = false;
                    break;
                case SDL_WINDOWEVENT:
                    if (ev.window.event == SDL_WINDOWEVENT_EXPOSED) dirty = true;
                    break;
                case SDL_USEREVENT:
                    action = held;
                    break;
                case SDL_KEYDOWN:
                    if (!ev.key.repeat) action = actionFromKey(ev.key.keysym.sym);
                    break;
                case SDL_CONTROLLERBUTTONDOWN:
                    action = actionFromButton(ev.cbutton.button);
                    break;
                case SDL_CONTROLLERAXISMOTION: {
                    if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTX)      stickX = ev.caxis.value;
                    else if (ev.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY) stickY = ev.caxis.value;
                    else break;
                    Action dir = actionFromStick(stickX, stickY, stickDir);
                    if (dir != stickDir) {
                        if (held == stickDir) held = Action::None; // the stick was driving the repeat
                        stickDir = dir;
                        action = dir;  // None on release; a direction acts like a d-pad press
                    }
                    break;
                }
                case SDL_KEYUP:
                    if (actionFromKey(ev.key.keysym.sym) == held) held = Action::None;
                    break;
                case SDL_CONTROLLERBUTTONUP:
                    if (actionFromButton(ev.cbutton.button) == held) held = Action::None;
                    break;
            }

            if (ev.type != SDL_USEREVENT && isDirection(action)) {
                held = action;
                nextRepeat = SDL_GetTicks() + kRepeatDelayMs;
            }

            switch (action) {
                case Action::Up:        model.move(0, -1); break;
                case Action::Down:      model.move(0, 1);  break;
                case Action::Left:      model.move(-1, 0); break;
                case Action::Right:     model.move(1, 0);  break;
                case Action::PageLeft:  model.move(-kPageJump, 0); break;
                case Action::PageRight: model.move(kPageJump, 0);  break;
                case Action::NextCategory:
                    if (!model.categories.empty()) {
                        model.row = (model.row + 1) % (int)model.categories.size();
                    }
                    break;
                case Action::OpenSettings: {
                    held = Action::None;
                    int sr, sc;
                    if (model.find("System", "System Settings", sr, sc)) {
                        model.row = sr;
                        model.categories[sr].col = sc;
                        launch(model, model.categories[sr].entries[sc]);
                    } else {
                        for (size_t r = 0; r < model.categories.size(); ++r) {
                            if (model.categories[r].name == "System") {
                                model.row = (int)r;
                                break;
                            }
                        }
                    }
                    break;
                }
                case Action::ToggleAutoStart: toggleAutoStart(model); break;
                case Action::Launch:
                    held = Action::None;
                    if (const Entry* e = model.selected()) {
                        launch(model, *e);
                        //running = false;
                    }
                    break;
                case Action::None: break;
            }

            if (action != Action::None) {
                dirty = true;
                lastActivity = SDL_GetTicks();
            }
        } while (running && SDL_PollEvent(&ev));
    }

    if (pad) SDL_GameControllerClose(pad);
    return 0;
}
