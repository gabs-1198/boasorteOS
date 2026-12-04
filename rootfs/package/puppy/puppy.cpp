#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <SDL2/SDL_ttf.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;

static const char* kFontFile      = "/usr/share/fonts/Inter_24pt-Medium.ttf";
static const char* kNotoFontFile  = "/usr/share/fonts/NotoSans.ttf";
static const char* kCjkFontFile   = "/usr/share/fonts/NotoSansSC.ttf";
static const char* kLangFile      = "/etc/player-flags/language";
static const char* kThemeFile     = "/etc/player-flags/theme_color";
static const char* kAppsFiles[]   = {"/usr/share/puppy/apps.puppy", "/home/player/apps.puppy"};
static const char* kPuppyFiles[]  = {"/home/player/.local/share/applications"};
static const char* kStateFile     = "/dev/shm/launcher_state";
static const char* kAutoStartFile = "/home/player/autolaunch";
static const char* kDataDir       = "/home/player/.local/share/puppy";
static const char* kFavoritesFile = "/home/player/.local/share/puppy/favorites.txt";
static const char* kRecentsFile   = "/home/player/.local/share/puppy/recents.txt";
static const char* kFallbackIcon  = "/usr/share/puppy/assets/fallback.png";
static const char* kToolsIcon     = "/usr/share/icons/system-settings.png";

constexpr int kScreenW            = 640;
constexpr int kScreenH            = 480;

constexpr int kTopBarH            = 46;
constexpr int kBottomBarH         = 56;
constexpr int kContentY           = kTopBarH;
constexpr int kContentH           = kScreenH - kTopBarH - kBottomBarH;

// Grid layout (3x2 cards for Consoles / Apps / System)
constexpr int kGridCols           = 3;
constexpr int kGridRows           = 2;
constexpr int kCellWidth          = 186;
constexpr int kCellHeight         = 148;
constexpr int kGapX               = 14;
constexpr int kGapY               = 14;
constexpr int kGridStartX         = (kScreenW - (kGridCols * kCellWidth + (kGridCols - 1) * kGapX)) / 2;
constexpr int kGridStartY         = kContentY + (kContentH - (kGridRows * kCellHeight + (kGridRows - 1) * kGapY)) / 2;

// Split List + Boxart layout (for Games, Favorites, Recents, Tools)
constexpr int kListX              = 16;
constexpr int kListY              = kContentY + 12;
constexpr int kListW              = 360;
constexpr int kListRowH           = 38;
constexpr int kListVisibleRows    = 9;
constexpr int kPreviewX           = kListX + kListW + 14;
constexpr int kPreviewW           = kScreenW - kPreviewX - 16;
constexpr int kPreviewH           = kContentH - 24;

constexpr int kTextMargin         = 16;
constexpr int kBorder             = 3;

constexpr Uint32 kBatteryPollMs   = 5000;
constexpr Uint32 kRepeatDelayMs   = 230;
constexpr Uint32 kRepeatRateMs    = 42;
constexpr Uint32 kInputPollMs     = 10;
constexpr int kStickPress         = 16000;
constexpr int kStickRelease       = 8000;
constexpr size_t kMaxCachedIcons  = 48;
constexpr size_t kMaxCachedTexts  = 160;
constexpr size_t kMaxRecents      = 24;

constexpr SDL_Color kWhite        {245, 246, 250, 255}; // #F5F6FA
constexpr SDL_Color kGrey         {168, 173, 186, 255}; // #A8ADBA
constexpr SDL_Color kDimGrey      {110, 115, 128, 255}; // #6E7380
constexpr SDL_Color kBlack        {15,  16,  20,  255}; // #0F1014
constexpr SDL_Color kYellow       {255, 205, 60,  255}; // #FFCD3C
constexpr SDL_Color kGreen        {76,  217, 115, 255}; // #4CD973
constexpr SDL_Color kTile         {42,  44,  54,  255}; // #2A2C36
constexpr SDL_Color kSurface      {35,  37,  45,  255}; // #23252D
constexpr SDL_Color kClear        {22,  23,  28,  255}; // #16171C
constexpr SDL_Color kPurple       {179, 136, 255, 255}; // #B388FF
constexpr SDL_Color kBlue         {77,  166, 255, 255}; // #4DA6FF
constexpr SDL_Color kRed          {255, 92,  108, 255}; // #FF5C6C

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

    // {zh, es, fr, pt, ru, id, de, ja, sw}
    struct TrRow {
        const char* en;
        const char* tr[9];
    };
    static const TrRow table[] = {
        // Main Tabs
        {"Favorites", {u8"收藏", u8"Favoritos", u8"Favoris", u8"Favoritos", u8"Избранное", u8"Favorit", u8"Favoriten", u8"お気に入り", u8"Vipendwa"}},
        {"Recents", {u8"最近", u8"Recientes", u8"Récents", u8"Recentes", u8"Недавние", u8"Terbaru", u8"Zuletzt", u8"履歴", u8"Hivi Karibuni"}},
        {"Consoles", {u8"主机", u8"Consolas", u8"Consoles", u8"Consoles", u8"Консоли", u8"Konsol", u8"Konsolen", u8"ゲーム機", u8"Dashibodi"}},
        {"Apps", {u8"应用", u8"Apps", u8"Apps", u8"Apps", u8"Прилож.", u8"Aplikasi", u8"Apps", u8"アプリ", u8"Programu"}},
        {"System", {u8"系统", u8"Sistema", u8"Système", u8"Sistema", u8"Система", u8"Sistem", u8"System", u8"システム", u8"Mfumo"}},
        {"Tools", {u8"工具", u8"Herramientas", u8"Outils", u8"Ferramentas", u8"Утилиты", u8"Alat", u8"Werkzeuge", u8"ツール", u8"Zana"}},
        {"System diagnostic and maintenance tools", {u8"系统诊断与维护工具", u8"Herramientas de diagnóstico y mantenimiento", u8"Outils de diagnostic et maintenance", u8"Ferramentas de diagnóstico e manutenção", u8"Инструменты диагностики и обслуживания", u8"Alat diagnostik dan pemeliharaan sistem", u8"Diagnose- und Wartungswerkzeuge", u8"システム診断・メンテナンスツール", u8"Zana za uchunguzi wa mfumo"}},

        // Quick Menu
        {"Quick Menu", {u8"快捷菜单", u8"Menú Rápido", u8"Menu Rapide", u8"Menu Rápido", u8"Быстрое меню", u8"Menu Cepat", u8"Schnellmenü", u8"クイックメニュー", u8"Menyu ya Haraka"}},
        {"Toggle Autolaunch", {u8"切换自动启动", u8"Alternar Autoinicio", u8"Basculer Démarrage Auto", u8"Alternar Autoinício", u8"Автозапуск", u8"Alihkan Mulai Otomatis", u8"Autostart umschalten", u8"自動起動を切替", u8"Badili Anzisha Kiotomatiki"}},
        {"Reload Catalog", {u8"重新扫描游戏", u8"Recargar Catálogo", u8"Recharger Catalogue", u8"Recarregar Catálogo", u8"Обновить список", u8"Muat Ulang Katalog", u8"Katalog neu laden", u8"カタログを再読込", u8"Pakia Upya Orodha"}},
        {"autolaunch", {u8"自启", u8"auto", u8"auto", u8"auto", u8"авто", u8"auto", u8"auto", u8"自動", u8"auto"}},

        // Empty States
        {"No favorites yet. Press [Y] on any game to add it.", {u8"暂无收藏。在任意游戏上按 [Y] 添加。", u8"Sin favoritos. Pulsa [Y] en un juego para añadirlo.", u8"Aucun favori. Appuyez sur [Y] sur un jeu.", u8"Sem favoritos ainda. Aperte [Y] em um jogo.", u8"Нет избранного. Нажмите [Y] на игре.", u8"Belum ada favorit. Tekan [Y] pada game.", u8"Keine Favoriten. Drücke [Y] bei einem Spiel.", u8"お気に入りなし。[Y]で追加できます。", u8"Hakuna vipendwa. Bonyeza [Y] kwenye mchezo."}},
        {"No recent games yet.", {u8"暂无最近游玩记录。", u8"Sin juegos recientes aún.", u8"Aucun jeu récent pour le moment.", u8"Nenhum jogo recente ainda.", u8"Пока нет недавних игр.", u8"Belum ada game terbaru.", u8"Noch keine kürzlichen Spiele.", u8"最近のプレイ履歴はありません。", u8"Hakuna michezo ya hivi karibuni."}},
        {"No ROMs found in HOME or TF-2.", {u8"在 HOME 或 TF-2 中未找到 ROM。", u8"No se encontraron ROMs en HOME o TF-2.", u8"Aucune ROM trouvée dans HOME ou TF-2.", u8"Nenhuma ROM encontrada em HOME ou TF-2.", u8"ROM-файлы не найдены в HOME или TF-2.", u8"ROM tidak ditemukan di HOME atau TF-2.", u8"Keine ROMs in HOME oder TF-2 gefunden.", u8"HOME または TF-2 に ROM が見つかりません。", u8"Hakuna ROM zilizopatikana."}},

        // Hints
        {"[A] Open  [L/R] Tab  [Y] Fav  [START] Menu  [SELECT] Config", {u8"[A] 打开  [L/R] 标签  [Y] 收藏  [START] 菜单  [SELECT] 设置", u8"[A] Abrir  [L/R] Pest.  [Y] Fav  [START] Menú  [SELECT] Ajustes", u8"[A] Ouvrir  [L/R] Onglet  [Y] Fav  [START] Menu  [SELECT] Config", u8"[A] Abrir  [L/R] Aba  [Y] Fav  [START] Menu  [SELECT] Config", u8"[A] Открыть  [L/R] Вкл.  [Y] Избр.  [START] Меню  [SELECT] Настр.", u8"[A] Buka  [L/R] Tab  [Y] Fav  [START] Menu  [SELECT] Setelan", u8"[A] Öffnen  [L/R] Tab  [Y] Fav  [START] Menü  [SELECT] Setup", u8"[A] 開く  [L/R] タブ  [Y] お気  [START] メニュー  [SELECT] 設定", u8"[A] Fungua  [L/R] Kichupo  [Y] Penda  [START] Menyu  [SELECT] Mipangilio"}},
        {"[A] Play  [B] Back  [L/R] Page  [Y] Fav  [START] Menu", {u8"[A] 运行  [B] 返回  [L/R] 翻页  [Y] 收藏  [START] 菜单", u8"[A] Jugar  [B] Volver  [L/R] Pág.  [Y] Fav  [START] Menú", u8"[A] Jouer  [B] Retour  [L/R] Page  [Y] Fav  [START] Menu", u8"[A] Jogar  [B] Voltar  [L/R] Pág.  [Y] Fav  [START] Menu", u8"[A] Играть  [B] Назад  [L/R] Стр.  [Y] Избр.  [START] Меню", u8"[A] Main  [B] Kembali  [L/R] Hal.  [Y] Fav  [START] Menu", u8"[A] Spielen  [B] Zurück  [L/R] Seite  [Y] Fav  [START] Menü", u8"[A] 遊ぶ  [B] 戻る  [L/R] 頁  [Y] お気  [START] メニュー", u8"[A] Cheza  [B] Rudi  [L/R] Ukurasa  [Y] Penda  [START] Menyu"}},
        {"[A] Select  [B / START] Close", {u8"[A] 选择  [B / START] 关闭", u8"[A] Seleccionar  [B / START] Cerrar", u8"[A] Choisir  [B / START] Fermer", u8"[A] Selecionar  [B / START] Fechar", u8"[A] Выбрать  [B / START] Закрыть", u8"[A] Pilih  [B / START] Tutup", u8"[A] Wählen  [B / START] Schließen", u8"[A] 決定  [B / START] 閉じる", u8"[A] Chagua  [B / START] Funga"}},

        // Built-in apps.puppy strings
        {"Applications", {u8"应用程序", u8"Aplicaciones", u8"Applications", u8"Aplicativos", u8"Приложения", u8"Aplikasi", u8"Anwendungen", u8"アプリ", u8"Programu"}},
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
        {"Learn how to use boasorteOS", {u8"了解如何使用 boasorteOS", u8"Aprende a usar boasorteOS", u8"Apprenez à utiliser boasorteOS", u8"Aprenda a usar o boasorteOS", u8"Узнайте, как пользоваться boasorteOS", u8"Pelajari cara menggunakan boasorteOS", u8"Lernen Sie boasorteOS kennen", u8"boasorteOS の使い方を学ぶ", u8"Jifunze jinsi ya kutumia boasorteOS"}},
        {"Learn how to use goodluckOS", {u8"了解如何使用 boasorteOS", u8"Aprende a usar boasorteOS", u8"Apprenez à utiliser boasorteOS", u8"Aprenda a usar o boasorteOS", u8"Узнайте, как пользоваться boasorteOS", u8"Pelajari cara menggunakan boasorteOS", u8"Lernen Sie boasorteOS kennen", u8"boasorteOS の使い方を学ぶ", u8"Jifunze jinsi ya kutumia boasorteOS"}},
        {"Credits", {u8"制作人员", u8"Créditos", u8"Crédits", u8"Créditos", u8"Авторы", u8"Kredit", u8"Mitwirkende", u8"クレジット", u8"Shukrani"}},
        {"Learn about the people who made boasorteOS", {u8"了解制作 boasorteOS 的团队", u8"Conoce a quienes crearon boasorteOS", u8"Découvrez les créateurs de boasorteOS", u8"Conheça quem criou o boasorteOS", u8"Узнайте о создателях boasorteOS", u8"Kenali pembuat boasorteOS", u8"Erfahren Sie mehr über die Macher von boasorteOS", u8"boasorteOS の制作者について", u8"Jua waliotengeneza boasorteOS"}},
        {"Learn about the people who made goodluckOS", {u8"了解制作 boasorteOS 的团队", u8"Conoce a quienes crearon boasorteOS", u8"Découvrez les créateurs de boasorteOS", u8"Conheça quem criou o boasorteOS", u8"Узнайте о создателях boasorteOS", u8"Kenali pembuat boasorteOS", u8"Erfahren Sie mehr über die Macher von boasorteOS", u8"boasorteOS の制作者について", u8"Jua waliotengeneza boasorteOS"}},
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
        {"It's Doom.", {u8"这就是毁灭战士 (Doom)。", u8"Es Doom.", u8"C'est Doom.", u8"É Doom.", u8"Это Doom.", u8"Ini Doom.", u8"Es ist Doom.", u8"Doom です。", u8"Ni Doom."}}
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
        for (auto& kv : slots) {
            if (kv.second.item.tex) SDL_DestroyTexture(kv.second.item.tex);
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

        bool operator==(const Key& o) const {
            return font == o.font && rgba == o.rgba && wrapW == o.wrapW && text == o.text;
        }
    };

    struct KeyHash {
        size_t operator()(const Key& k) const {
            size_t h = std::hash<const void*>{}(k.font);
            h ^= std::hash<uint32_t>{}(k.rgba) + 0x9e3779b9 + (h << 6) + (h >> 2);
            h ^= std::hash<int>{}(k.wrapW) + 0x9e3779b9 + (h << 6) + (h >> 2);
            h ^= std::hash<std::string>{}(k.text) + 0x9e3779b9 + (h << 6) + (h >> 2);
            return h;
        }
    };

    struct Slot {
        CachedText item;
        uint64_t lastUsed = 0;
    };

    SDL_Renderer* renderer;
    std::unordered_map<Key, Slot, KeyHash> slots;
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
        for (auto& kv : slots) if (kv.second.icon.tex) SDL_DestroyTexture(kv.second.icon.tex);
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
    std::unordered_map<std::string, Slot> slots;
    uint64_t clock = 0;

    Icon load(const std::string& path) {
        Icon icon;
        SDL_Surface* loaded = IMG_Load(path.c_str());
        if (!loaded) return icon;
        SDL_Surface* src = SDL_ConvertSurfaceFormat(loaded, SDL_PIXELFORMAT_RGBA32, 0);
        SDL_FreeSurface(loaded);
        if (!src) return icon;

        SDL_Surface* result = src;
        constexpr int kMaxDim = 220;
        if (src->w > kMaxDim || src->h > kMaxDim) {
            float scale = std::min((float)kMaxDim / src->w, (float)kMaxDim / src->h);
            int nw = std::max(1, (int)std::lround(src->w * scale));
            int nh = std::max(1, (int)std::lround(src->h * scale));
            SDL_Surface* out = SDL_CreateRGBSurfaceWithFormat(0, nw, nh, 32, SDL_PIXELFORMAT_RGBA32);
            if (!out) { SDL_FreeSurface(src); return icon; }
            SDL_SetSurfaceBlendMode(src, SDL_BLENDMODE_NONE);
            SDL_SoftStretchLinear(src, nullptr, out, nullptr);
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
    bool terminal = false;
    bool isFolder = false;
    std::string folderKey;
    size_t folderCount = 0;
    std::string command;
    std::string iconPath;

    std::string id() const {
        return category + "\t" + name;
    }
};

struct ConsoleGroup {
    std::string name;
    std::string displayName;
    std::string description;
    std::string displayDescription;
    std::string iconPath;
    std::vector<Entry> entries;
    int selectedIdx = 0;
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
            rec.entry.terminal           = !get("TERMINAL").empty() && get("TERMINAL") != "0";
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

static std::vector<fs::path> findExternalMounts() {
    std::vector<fs::path> mounts;
    std::error_code ec;
    for (fs::directory_iterator it("/media", ec), end; !ec && it != end; it.increment(ec)) {
        if (!it->is_directory(ec)) continue;
        std::string name = it->path().filename().string();
        if (name.compare(0, 9, "external-") == 0) {
            mounts.push_back(it->path());
        }
    }
    return mounts;
}

static std::vector<std::string> expandExternalMounts(const std::vector<std::string>& dirs,
                                                     const std::vector<fs::path>& extraMounts) {
    static const std::string kPrefix = "/media/external/";
    std::vector<std::string> out = dirs;
    std::error_code ec;
    for (const auto& d : dirs) {
        if (d.compare(0, kPrefix.size(), kPrefix) != 0) continue;
        std::string suffix = d.substr(kPrefix.size());
        for (const auto& m : extraMounts) {
            fs::path extra = m / suffix;
            if (fs::is_directory(extra, ec)) out.push_back(extra.string());
        }
    }
    return out;
}

// Build O(1) lookup map from lowercase file stem -> full icon path once per archive.
static std::unordered_map<std::string, std::string> buildIconIndex(const std::vector<std::string>& iconDirs,
                                                                   const std::vector<fs::path>& extraMounts) {
    std::unordered_map<std::string, std::string> index;
    for (const auto& dir : expandExternalMounts(iconDirs, extraMounts)) {
        std::error_code ec;
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code ec2;
            if (!it->is_regular_file(ec2)) continue;
            const fs::path& p = it->path();
            std::string ext = lower(p.extension().string());
            if (ext != ".png" && ext != ".jpg" && ext != ".jpeg") continue;
            std::string stem = lower(p.stem().string());
            if (index.find(stem) == index.end()) {
                index.emplace(std::move(stem), p.string());
            }
        }
    }
    return index;
}

static std::vector<Entry> expandArchive(const Archive& a, const std::vector<fs::path>& extraMounts) {
    std::unordered_set<std::string> exts;
    for (auto e : a.exts) {
        if (!e.empty() && e[0] == '.') e.erase(0, 1);
        exts.insert(lower(e));
    }

    auto iconIndex = buildIconIndex(a.iconDirs, extraMounts);
    std::unordered_set<std::string> seenNames;
    std::vector<Entry> out;

    for (const auto& dir : expandExternalMounts(a.dirs, extraMounts)) {
        std::error_code ec;
        for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code ec2;
            if (!it->is_regular_file(ec2)) continue;

            const fs::path& p = it->path();
            std::string fname = p.filename().string();
            if (fname.empty() || fname[0] == '.') continue;

            std::string ext = lower(p.extension().string());
            if (!ext.empty()) ext.erase(0, 1);
            if (!exts.empty() && exts.find(ext) == exts.end()) continue;

            std::string stem = p.stem().string();
            if (!seenNames.insert(stem).second) continue;

            Entry e;
            e.category           = a.name;
            e.name               = stem;
            e.description        = a.description;
            e.displayCategory    = a.displayName;
            e.displayName        = stem;
            e.displayDescription = a.displayDescription;
            e.command            = buildArchiveCommand(a.command, p.string());
            e.terminal           = false;
            auto iconIt = iconIndex.find(lower(stem));
            e.iconPath           = (iconIt != iconIndex.end()) ? iconIt->second : a.defaultIcon;
            out.push_back(std::move(e));
        }
    }

    std::sort(out.begin(), out.end(), [](const Entry& l, const Entry& r) {
        return lower(l.name) < lower(r.name);
    });
    return out;
}

enum class MainTab { Favorites = 0, Recents = 1, Consoles = 2, Apps = 3, System = 4, Count = 5 };
enum class ViewMode { TopLevel, SubList, QuickMenu };

struct Model {
    MainTab tab = MainTab::Consoles;
    ViewMode view = ViewMode::TopLevel;

    std::vector<Entry> favorites;
    std::vector<Entry> recents;
    std::vector<ConsoleGroup> consoles;
    std::vector<Entry> apps;
    std::vector<Entry> system;
    std::vector<Entry> tools;

    // Cursors per top-level tab
    int favIdx = 0;
    int recIdx = 0;
    int consoleIdx = 0;
    int appIdx = 0;
    int sysIdx = 0;

    // Sub-list state (either a ConsoleGroup index >= 0, or -1 when viewing Tools)
    int activeConsoleIdx = -1;
    bool viewingTools = false;
    int toolsIdx = 0;

    // Quick Menu state
    ViewMode preQuickView = ViewMode::TopLevel;
    int quickIdx = 0;

    // Autolaunch target ("category\tname")
    std::string autoStartId;

    // Fast lookup of all launchable entries by id ("category\tname")
    std::unordered_map<std::string, Entry> allEntries;

    bool isAutoStart(const Entry& e) const {
        return !e.isFolder && !autoStartId.empty() && e.id() == autoStartId;
    }

    bool isFavorite(const std::string& id) const {
        for (const auto& f : favorites) {
            if (f.id() == id) return true;
        }
        return false;
    }

    const Entry* selected() const {
        if (view == ViewMode::SubList) {
            if (viewingTools) {
                if (toolsIdx >= 0 && toolsIdx < (int)tools.size()) return &tools[toolsIdx];
                return nullptr;
            }
            if (activeConsoleIdx >= 0 && activeConsoleIdx < (int)consoles.size()) {
                const auto& cg = consoles[activeConsoleIdx];
                if (cg.selectedIdx >= 0 && cg.selectedIdx < (int)cg.entries.size()) {
                    return &cg.entries[cg.selectedIdx];
                }
            }
            return nullptr;
        }

        switch (tab) {
            case MainTab::Favorites:
                return (favIdx >= 0 && favIdx < (int)favorites.size()) ? &favorites[favIdx] : nullptr;
            case MainTab::Recents:
                return (recIdx >= 0 && recIdx < (int)recents.size()) ? &recents[recIdx] : nullptr;
            case MainTab::Apps:
                return (appIdx >= 0 && appIdx < (int)apps.size()) ? &apps[appIdx] : nullptr;
            case MainTab::System:
                return (sysIdx >= 0 && sysIdx < (int)system.size()) ? &system[sysIdx] : nullptr;
            case MainTab::Consoles:
                return nullptr;
            default:
                return nullptr;
        }
    }

    const ConsoleGroup* selectedConsole() const {
        if (tab == MainTab::Consoles && view == ViewMode::TopLevel &&
            consoleIdx >= 0 && consoleIdx < (int)consoles.size()) {
            return &consoles[consoleIdx];
        }
        return nullptr;
    }
};

static std::vector<std::string> readIdList(const char* path) {
    std::vector<std::string> ids;
    std::ifstream in(path);
    std::string line;
    while (in && std::getline(in, line)) {
        line = trim(line);
        if (!line.empty()) ids.push_back(line);
    }
    return ids;
}

static void writeIdList(const char* path, const std::vector<Entry>& items) {
    std::error_code ec;
    fs::create_directories(kDataDir, ec);
    std::ofstream out(path);
    if (!out) return;
    for (const auto& e : items) {
        out << e.id() << "\n";
    }
}

static void toggleFavorite(Model& m) {
    const Entry* sel = m.selected();
    if (!sel || sel->isFolder) return;
    std::string id = sel->id();

    for (auto it = m.favorites.begin(); it != m.favorites.end(); ++it) {
        if (it->id() == id) {
            m.favorites.erase(it);
            if (m.favIdx >= (int)m.favorites.size()) {
                m.favIdx = std::max(0, (int)m.favorites.size() - 1);
            }
            writeIdList(kFavoritesFile, m.favorites);
            return;
        }
    }

    m.favorites.push_back(*sel);
    writeIdList(kFavoritesFile, m.favorites);
}

static bool shouldRecordRecent(const Entry& e) {
    if (e.isFolder) return false;
    if (e.category == "System" || e.category == "Tools" || e.category == "Terminal") return false;
    return true;
}

static void recordRecent(Model& m, const Entry& e) {
    if (!shouldRecordRecent(e)) return;
    std::string id = e.id();
    for (auto it = m.recents.begin(); it != m.recents.end(); ++it) {
        if (it->id() == id) {
            m.recents.erase(it);
            break;
        }
    }
    m.recents.insert(m.recents.begin(), e);
    if (m.recents.size() > kMaxRecents) m.recents.resize(kMaxRecents);
    writeIdList(kRecentsFile, m.recents);
}

static void loadCatalog(Model& m, const std::string& lang) {
    std::vector<Record> records;
    for (const char* path : kAppsFiles) parseAppsFile(path, records, lang);

    for (const auto& path : kPuppyFiles) {
        std::error_code ec;
        if (!fs::exists(path, ec) || !fs::is_directory(path, ec)) continue;
        for (fs::directory_iterator it(path, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->path().extension() == ".puppy") {
                parseAppsFile(it->path().string(), records, lang);
            }
        }
    }

    m.consoles.clear();
    m.apps.clear();
    m.system.clear();
    m.tools.clear();
    m.allEntries.clear();

    std::vector<fs::path> extraMounts = findExternalMounts();

    for (const auto& rec : records) {
        if (rec.isArchive) {
            std::vector<Entry> roms = expandArchive(rec.archive, extraMounts);
            if (roms.empty()) continue;
            ConsoleGroup cg;
            cg.name               = rec.archive.name;
            cg.displayName        = rec.archive.displayName;
            cg.description        = rec.archive.description;
            cg.displayDescription = rec.archive.displayDescription;
            cg.iconPath           = rec.archive.defaultIcon;
            for (const auto& rom : roms) m.allEntries[rom.id()] = rom;
            cg.entries            = std::move(roms);
            m.consoles.push_back(std::move(cg));
        } else {
            const Entry& e = rec.entry;
            m.allEntries[e.id()] = e;
            if (e.category == "System") {
                m.system.push_back(e);
            } else if (e.category == "Tools" || e.category == "Terminal") {
                m.tools.push_back(e);
            } else {
                m.apps.push_back(e);
            }
        }
    }

    if (!m.tools.empty()) {
        Entry folder;
        folder.category           = "System";
        folder.name               = "Tools";
        folder.displayCategory    = translateBuiltIn(lang, "System");
        folder.displayName        = translateBuiltIn(lang, "Tools");
        folder.displayDescription = translateBuiltIn(lang, "System diagnostic and maintenance tools");
        folder.iconPath           = kToolsIcon;
        folder.isFolder           = true;
        folder.folderKey          = "Tools";
        folder.folderCount        = m.tools.size();

        // Insert Tools right before Reboot/Power Off if present, or at the end
        auto it = std::find_if(m.system.begin(), m.system.end(), [](const Entry& s) {
            return s.name == "Reboot" || s.name == "Power Off";
        });
        m.system.insert(it, std::move(folder));
    }

    // Rebuild favorites & recents from saved IDs against current catalog
    m.favorites.clear();
    for (const auto& id : readIdList(kFavoritesFile)) {
        auto it = m.allEntries.find(id);
        if (it != m.allEntries.end()) m.favorites.push_back(it->second);
    }

    m.recents.clear();
    for (const auto& id : readIdList(kRecentsFile)) {
        auto it = m.allEntries.find(id);
        if (it != m.allEntries.end()) m.recents.push_back(it->second);
    }

    // Clamp cursors
    m.favIdx     = std::clamp(m.favIdx, 0, std::max(0, (int)m.favorites.size() - 1));
    m.recIdx     = std::clamp(m.recIdx, 0, std::max(0, (int)m.recents.size() - 1));
    m.consoleIdx = std::clamp(m.consoleIdx, 0, std::max(0, (int)m.consoles.size() - 1));
    m.appIdx     = std::clamp(m.appIdx, 0, std::max(0, (int)m.apps.size() - 1));
    m.sysIdx     = std::clamp(m.sysIdx, 0, std::max(0, (int)m.system.size() - 1));
    m.toolsIdx   = std::clamp(m.toolsIdx, 0, std::max(0, (int)m.tools.size() - 1));

    if (m.consoles.empty() && m.tab == MainTab::Consoles && !m.apps.empty()) {
        m.tab = MainTab::Apps;
    }
}

static void writeAutoStart(const Entry& e) {
    std::ofstream out(kAutoStartFile);
    if (out) out << "# " << e.category << "\t" << e.name << "\n" << e.command << "\n";
}

static void clearAutoStart() {
    std::error_code ec;
    fs::remove(kAutoStartFile, ec);
}

static std::string readAutoStartId() {
    std::ifstream in(kAutoStartFile);
    std::string line;
    if (!in || !std::getline(in, line) || line.compare(0, 2, "# ") != 0) return {};
    size_t tab = line.find('\t', 2);
    if (tab == std::string::npos) return {};
    return line.substr(2, tab - 2) + "\t" + line.substr(tab + 1);
}

static void toggleAutoStart(Model& m) {
    const Entry* e = m.selected();
    if (!e || e->isFolder) return;
    if (m.isAutoStart(*e)) {
        clearAutoStart();
        m.autoStartId.clear();
    } else {
        writeAutoStart(*e);
        m.autoStartId = e->id();
    }
}

static void saveCursorState(const Model& m, const Entry* e) {
    std::ofstream state(kStateFile);
    if (!state) return;
    state << (int)m.tab << "\n";
    if (m.view == ViewMode::SubList) {
        if (m.viewingTools) state << "TOOLS\n";
        else if (m.activeConsoleIdx >= 0 && m.activeConsoleIdx < (int)m.consoles.size()) {
            state << "CONSOLE:" << m.consoles[m.activeConsoleIdx].name << "\n";
        } else {
            state << "TOP\n";
        }
    } else {
        state << "TOP\n";
    }
    state << (e ? e->id() : "") << "\n";
}

static void restoreCursorState(Model& m) {
    std::ifstream in(kStateFile);
    std::string tabLine, subLine, idLine;
    if (!in || !std::getline(in, tabLine) || !std::getline(in, subLine)) return;
    std::getline(in, idLine);

    int t = std::atoi(tabLine.c_str());
    if (t >= 0 && t < (int)MainTab::Count) m.tab = (MainTab)t;

    if (subLine == "TOOLS" && !m.tools.empty()) {
        m.tab = MainTab::System;
        m.view = ViewMode::SubList;
        m.viewingTools = true;
        for (size_t i = 0; i < m.tools.size(); ++i) {
            if (m.tools[i].id() == idLine) { m.toolsIdx = (int)i; break; }
        }
        return;
    }

    if (subLine.compare(0, 8, "CONSOLE:") == 0) {
        std::string cname = subLine.substr(8);
        for (size_t ci = 0; ci < m.consoles.size(); ++ci) {
            if (m.consoles[ci].name == cname) {
                m.tab = MainTab::Consoles;
                m.consoleIdx = (int)ci;
                m.activeConsoleIdx = (int)ci;
                m.view = ViewMode::SubList;
                m.viewingTools = false;
                for (size_t ei = 0; ei < m.consoles[ci].entries.size(); ++ei) {
                    if (m.consoles[ci].entries[ei].id() == idLine) {
                        m.consoles[ci].selectedIdx = (int)ei;
                        break;
                    }
                }
                return;
            }
        }
    }

    // Top-level cursor restore
    auto findIn = [&](const std::vector<Entry>& vec, int& idx) {
        for (size_t i = 0; i < vec.size(); ++i) {
            if (vec[i].id() == idLine) { idx = (int)i; return; }
        }
    };
    switch (m.tab) {
        case MainTab::Favorites: findIn(m.favorites, m.favIdx); break;
        case MainTab::Recents:   findIn(m.recents, m.recIdx); break;
        case MainTab::Apps:      findIn(m.apps, m.appIdx); break;
        case MainTab::System:    findIn(m.system, m.sysIdx); break;
        case MainTab::Consoles:
            for (size_t i = 0; i < m.consoles.size(); ++i) {
                if (m.consoles[i].name == idLine) { m.consoleIdx = (int)i; break; }
            }
            break;
        default: break;
    }
}

static void launchEntry(Model& m, const Entry& e) {
    saveCursorState(m, &e);
    recordRecent(m, e);

    std::ostringstream commandStream;
    commandStream << "doas appctl launch-application " << shellQuote(e.command);
    if (e.terminal) commandStream << " 1";
    commandStream << "\n";

    int exitCode = std::system(commandStream.str().c_str());
    (void)exitCode;
}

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
    if (!cachedBatPath.empty() && readFrom(cachedBatPath, info)) return info;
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
    return info;
}

class Ui {
public:
    explicit Ui(const std::string& lang, SDL_Color accent)
        : lang_(lang),
          accent_(accent),
          autostartLabel_(translateBuiltIn(lang, "autolaunch")),
          hintsTop_(translateBuiltIn(lang, "[A] Open  [L/R] Tab  [Y] Fav  [START] Menu  [SELECT] Config")),
          hintsList_(translateBuiltIn(lang, "[A] Play  [B] Back  [L/R] Page  [Y] Fav  [START] Menu")),
          hintsQuick_(translateBuiltIn(lang, "[A] Select  [B / START] Close")) {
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
        tabFont   = TTF_OpenFont(fontPath, 15);
        uiFont    = TTF_OpenFont(fontPath, 16);
        titleFont = TTF_OpenFont(fontPath, 20);
        descFont  = TTF_OpenFont(fontPath, 14);
        badgeFont = TTF_OpenFont(fontPath, 12);
        if (!tabFont || !uiFont || !titleFont || !descFont || !badgeFont)
            std::cerr << "Warning: could not load font " << fontPath << "\n";

        icons = std::make_unique<IconCache>(renderer, kFallbackIcon);
        texts = std::make_unique<TextCache>(renderer);
        ok_ = true;
    }

    ~Ui() {
        texts.reset();
        icons.reset();
        for (TTF_Font* f : {tabFont, uiFont, titleFont, descFont, badgeFont}) if (f) TTF_CloseFont(f);
        if (renderer) SDL_DestroyRenderer(renderer);
        if (window) SDL_DestroyWindow(window);
        if (sdlUp) { TTF_Quit(); IMG_Quit(); SDL_Quit(); }
    }

    Ui(const Ui&) = delete;
    Ui& operator=(const Ui&) = delete;

    bool ok() const { return ok_; }
    void setAccentColor(SDL_Color accent) { accent_ = accent; }

    void render(const Model& m, const BatteryInfo& battery, const std::vector<std::string>& quickItems) {
        SDL_SetRenderDrawColor(renderer, kClear.r, kClear.g, kClear.b, kClear.a);
        SDL_RenderClear(renderer);

        if (m.view == ViewMode::SubList ||
            (m.view == ViewMode::QuickMenu && m.preQuickView == ViewMode::SubList)) {
            renderSubList(m);
        } else {
            renderTopLevel(m);
        }

        drawTopBar(m, battery);
        drawBottomBar(m);

        if (m.view == ViewMode::QuickMenu) {
            drawQuickMenu(m, quickItems);
        }

        SDL_RenderPresent(renderer);
    }

private:
    std::string lang_;
    SDL_Color accent_;
    std::string autostartLabel_;
    std::string hintsTop_;
    std::string hintsList_;
    std::string hintsQuick_;
    bool sdlUp = false, ok_ = false;
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    TTF_Font *tabFont = nullptr, *uiFont = nullptr, *titleFont = nullptr, *descFont = nullptr, *badgeFont = nullptr;
    std::unique_ptr<IconCache> icons;
    std::unique_ptr<TextCache> texts;

    void drawCard(int x, int y, const std::string& iconPath, const std::string& title,
                  const std::string& badgeStr, bool selected, bool isAutostart, bool isFav) {
        SDL_Rect cell{x, y, kCellWidth, kCellHeight};
        SDL_SetRenderDrawColor(renderer, kTile.r, kTile.g, kTile.b, kTile.a);
        SDL_RenderFillRect(renderer, &cell);

        const int labelBarH = 30;
        const int iconAreaH = kCellHeight - labelBarH;
        IconCache::Icon icon = icons->get(iconPath);
        if (icon.tex) {
            int dw = icon.w;
            int dh = icon.h;
            if (dh > iconAreaH - 12) {
                float s = (float)(iconAreaH - 12) / dh;
                dh = iconAreaH - 12;
                dw = (int)(dw * s);
            }
            if (dw > kCellWidth - 18) {
                float s = (float)(kCellWidth - 18) / dw;
                dw = kCellWidth - 18;
                dh = (int)(dh * s);
            }
            SDL_Rect dst{x + (kCellWidth - dw) / 2, y + (iconAreaH - dh) / 2, dw, dh};
            SDL_RenderCopy(renderer, icon.tex, nullptr, &dst);
        }

        SDL_Rect strip{x, y + iconAreaH, kCellWidth, labelBarH};
        SDL_SetRenderDrawColor(renderer, kSurface.r, kSurface.g, kSurface.b, 240);
        SDL_RenderFillRect(renderer, &strip);
        if (uiFont && !title.empty()) {
            texts->draw(uiFont, title, x + 8, y + iconAreaH + 5,
                        selected ? accent_ : kWhite, kCellWidth - 16);
        }

        if (selected) {
            SDL_SetRenderDrawColor(renderer, accent_.r, accent_.g, accent_.b, accent_.a);
            SDL_Rect strips[4] = {
                {x, y, kCellWidth, kBorder},
                {x, y + kCellHeight - kBorder, kCellWidth, kBorder},
                {x, y, kBorder, kCellHeight},
                {x + kCellWidth - kBorder, y, kBorder, kCellHeight},
            };
            SDL_RenderFillRects(renderer, strips, 4);
        }

        if (!badgeStr.empty() && badgeFont) {
            int tw = texts->width(badgeFont, badgeStr, kWhite);
            int th = TTF_FontHeight(badgeFont);
            int bw = tw + 10;
            SDL_Rect badge{x + kCellWidth - bw - 6, y + 6, bw, th + 4};
            SDL_SetRenderDrawColor(renderer, kBlack.r, kBlack.g, kBlack.b, 200);
            SDL_RenderFillRect(renderer, &badge);
            texts->draw(badgeFont, badgeStr, badge.x + 5, badge.y + 2, selected ? accent_ : kGrey);
        }

        if (isAutostart && badgeFont) {
            int tw = texts->width(badgeFont, autostartLabel_, kBlack);
            int th = TTF_FontHeight(badgeFont);
            SDL_Rect badge{x + 6, y + 6, tw + 10, th + 4};
            SDL_SetRenderDrawColor(renderer, accent_.r, accent_.g, accent_.b, accent_.a);
            SDL_RenderFillRect(renderer, &badge);
            texts->draw(badgeFont, autostartLabel_, badge.x + 5, badge.y + 2, kBlack);
        } else if (isFav && badgeFont) {
            int tw = texts->width(badgeFont, "*", kBlack);
            int th = TTF_FontHeight(badgeFont);
            SDL_Rect badge{x + 6, y + 6, tw + 10, th + 4};
            SDL_SetRenderDrawColor(renderer, kYellow.r, kYellow.g, kYellow.b, 230);
            SDL_RenderFillRect(renderer, &badge);
            texts->draw(badgeFont, "*", badge.x + 5, badge.y + 2, kBlack);
        }
    }

    void drawGridEntries(const std::vector<Entry>& items, int selIdx, const Model& m) {
        int page = selIdx / (kGridCols * kGridRows);
        int start = page * (kGridCols * kGridRows);
        int end = std::min((int)items.size(), start + kGridCols * kGridRows);
        for (int i = start; i < end; ++i) {
            int local = i - start;
            int col = local % kGridCols;
            int row = local / kGridCols;
            int x = kGridStartX + col * (kCellWidth + kGapX);
            int y = kGridStartY + row * (kCellHeight + kGapY);
            const Entry& e = items[i];
            std::string badge = e.isFolder ? std::to_string(e.folderCount) : "";
            drawCard(x, y, e.iconPath, e.displayName, badge, i == selIdx,
                     m.isAutoStart(e), m.isFavorite(e.id()));
        }
    }

    void drawSplitList(const std::vector<Entry>& items, int selIdx, const std::string& headerSub,
                       const std::string& emptyMsg, const Model& m) {
        if (items.empty()) {
            if (uiFont) {
                int w = texts->width(uiFont, emptyMsg, kGrey);
                texts->draw(uiFont, emptyMsg, std::max(kTextMargin, (kScreenW - w) / 2),
                            kContentY + kContentH / 2 - 12, kGrey, kScreenW - 2 * kTextMargin);
            }
            return;
        }

        // Scroll window keeping selected row centered when possible
        int total = (int)items.size();
        int start = 0;
        if (total > kListVisibleRows) {
            start = std::clamp(selIdx - kListVisibleRows / 2, 0, total - kListVisibleRows);
        }
        int end = std::min(total, start + kListVisibleRows);

        // Left list panel background
        SDL_Rect listBg{kListX, kListY, kListW, kListVisibleRows * kListRowH};
        SDL_SetRenderDrawColor(renderer, kSurface.r, kSurface.g, kSurface.b, 200);
        SDL_RenderFillRect(renderer, &listBg);

        for (int i = start; i < end; ++i) {
            const Entry& e = items[i];
            int y = kListY + (i - start) * kListRowH;
            bool sel = (i == selIdx);

            if (sel) {
                SDL_Rect rowRect{kListX, y, kListW, kListRowH};
                SDL_SetRenderDrawColor(renderer, accent_.r, accent_.g, accent_.b, 255);
                SDL_RenderFillRect(renderer, &rowRect);
            } else if ((i - start) % 2 == 1) {
                SDL_Rect rowRect{kListX, y, kListW, kListRowH};
                SDL_SetRenderDrawColor(renderer, kTile.r, kTile.g, kTile.b, 90);
                SDL_RenderFillRect(renderer, &rowRect);
            }

            std::string prefix;
            if (m.isFavorite(e.id())) prefix += "* ";
            std::string label = prefix + e.displayName;

            int rightPad = 10;
            if (m.isAutoStart(e) && badgeFont) {
                int bw = texts->width(badgeFont, autostartLabel_, kBlack) + 10;
                int bh = TTF_FontHeight(badgeFont) + 4;
                SDL_Rect b{kListX + kListW - bw - 8, y + (kListRowH - bh) / 2, bw, bh};
                SDL_SetRenderDrawColor(renderer, sel ? kBlack.r : accent_.r,
                                                 sel ? kBlack.g : accent_.g,
                                                 sel ? kBlack.b : accent_.b, 255);
                SDL_RenderFillRect(renderer, &b);
                texts->draw(badgeFont, autostartLabel_, b.x + 5, b.y + 2, sel ? accent_ : kBlack);
                rightPad = bw + 16;
            }

            if (uiFont) {
                texts->draw(uiFont, label, kListX + 12, y + 9,
                            sel ? kBlack : kWhite, kListW - 12 - rightPad);
            }
        }

        // Scrollbar indicator if list overflows
        if (total > kListVisibleRows) {
            int trackH = kListVisibleRows * kListRowH;
            int thumbH = std::max(24, (trackH * kListVisibleRows) / total);
            int maxStart = total - kListVisibleRows;
            int thumbY = kListY + ((trackH - thumbH) * start) / std::max(1, maxStart);
            SDL_Rect thumb{kListX + kListW - 4, thumbY, 4, thumbH};
            SDL_SetRenderDrawColor(renderer, accent_.r, accent_.g, accent_.b, 180);
            SDL_RenderFillRect(renderer, &thumb);
        }

        // Right Preview / Boxart Panel
        const Entry& cur = items[selIdx];
        SDL_Rect prevBg{kPreviewX, kListY, kPreviewW, kPreviewH};
        SDL_SetRenderDrawColor(renderer, kSurface.r, kSurface.g, kSurface.b, 230);
        SDL_RenderFillRect(renderer, &prevBg);
        SDL_SetRenderDrawColor(renderer, kTile.r, kTile.g, kTile.b, 255);
        SDL_RenderDrawRect(renderer, &prevBg);

        const int artAreaH = 210;
        IconCache::Icon icon = icons->get(cur.iconPath);
        if (icon.tex) {
            int maxW = kPreviewW - 24;
            int maxH = artAreaH - 16;
            int dw = icon.w;
            int dh = icon.h;
            float s = std::min((float)maxW / std::max(1, dw), (float)maxH / std::max(1, dh));
            if (s < 1.0f || (dw < 96 && dh < 96)) {
                s = std::min(s, 2.0f);
                dw = (int)(dw * s);
                dh = (int)(dh * s);
            }
            SDL_Rect dst{kPreviewX + (kPreviewW - dw) / 2, kListY + 12 + (maxH - dh) / 2, dw, dh};
            SDL_RenderCopy(renderer, icon.tex, nullptr, &dst);
        }

        int infoY = kListY + artAreaH + 6;
        SDL_SetRenderDrawColor(renderer, kTile.r, kTile.g, kTile.b, 255);
        SDL_RenderDrawLine(renderer, kPreviewX + 12, infoY, kPreviewX + kPreviewW - 12, infoY);
        infoY += 10;

        if (uiFont) {
            std::string sub = headerSub.empty() ? cur.displayCategory : headerSub;
            texts->draw(uiFont, sub, kPreviewX + 12, infoY, accent_, kPreviewW - 24);
            infoY += 24;
        }
        if (descFont) {
            std::string desc = cur.displayDescription.empty() ? cur.displayName : cur.displayDescription;
            texts->draw(descFont, desc, kPreviewX + 12, infoY, kGrey, 0, kPreviewW - 24);
        }
    }

    void renderTopLevel(const Model& m) {
        switch (m.tab) {
            case MainTab::Favorites:
                drawSplitList(m.favorites, m.favIdx, "",
                              translateBuiltIn(lang_, "No favorites yet. Press [Y] on any game to add it."), m);
                break;
            case MainTab::Recents:
                drawSplitList(m.recents, m.recIdx, "",
                              translateBuiltIn(lang_, "No recent games yet."), m);
                break;
            case MainTab::Consoles:
                if (m.consoles.empty()) {
                    std::string msg = translateBuiltIn(lang_, "No ROMs found in HOME or TF-2.");
                    if (uiFont) {
                        int w = texts->width(uiFont, msg, kGrey);
                        texts->draw(uiFont, msg, std::max(kTextMargin, (kScreenW - w) / 2),
                                    kContentY + kContentH / 2 - 12, kGrey, kScreenW - 2 * kTextMargin);
                    }
                } else {
                    int page = m.consoleIdx / (kGridCols * kGridRows);
                    int start = page * (kGridCols * kGridRows);
                    int end = std::min((int)m.consoles.size(), start + kGridCols * kGridRows);
                    for (int i = start; i < end; ++i) {
                        int local = i - start;
                        int col = local % kGridCols;
                        int row = local / kGridCols;
                        int x = kGridStartX + col * (kCellWidth + kGapX);
                        int y = kGridStartY + row * (kCellHeight + kGapY);
                        const ConsoleGroup& cg = m.consoles[i];
                        drawCard(x, y, cg.iconPath, cg.displayName,
                                 std::to_string(cg.entries.size()), i == m.consoleIdx, false, false);
                    }
                }
                break;
            case MainTab::Apps:
                drawGridEntries(m.apps, m.appIdx, m);
                break;
            case MainTab::System:
                drawGridEntries(m.system, m.sysIdx, m);
                break;
            default:
                break;
        }
    }

    void renderSubList(const Model& m) {
        if (m.viewingTools) {
            drawSplitList(m.tools, m.toolsIdx, translateBuiltIn(lang_, "Tools"), "", m);
        } else if (m.activeConsoleIdx >= 0 && m.activeConsoleIdx < (int)m.consoles.size()) {
            const ConsoleGroup& cg = m.consoles[m.activeConsoleIdx];
            drawSplitList(cg.entries, cg.selectedIdx, cg.displayName, "", m);
        }
    }

    void drawTopBar(const Model& m, const BatteryInfo& battery) {
        SDL_Rect topBar{0, 0, kScreenW, kTopBarH};
        SDL_SetRenderDrawColor(renderer, kSurface.r, kSurface.g, kSurface.b, kSurface.a);
        SDL_RenderFillRect(renderer, &topBar);

        // Battery pill (right)
        std::string batStr = (battery.capacity >= 0)
            ? (std::to_string(battery.capacity) + "%" + (battery.charging ? "+" : ""))
            : "AC";
        SDL_Color batColor = battery.charging ? kGreen
                           : (battery.capacity >= 0 && battery.capacity <= 15) ? kYellow : kWhite;
        int batTextW = texts->width(tabFont, batStr, batColor);
        int batPillW = batTextW + 14;
        int batPillX = kScreenW - kTextMargin - batPillW;
        SDL_Rect batPill{batPillX, 9, batPillW, 28};
        SDL_SetRenderDrawColor(renderer, kTile.r, kTile.g, kTile.b, kTile.a);
        SDL_RenderFillRect(renderer, &batPill);
        texts->draw(tabFont, batStr, batPillX + 7, 14, batColor);

        // Counter (e.g., 3/42)
        int curIdx = -1, total = 0;
        if (m.view == ViewMode::SubList ||
            (m.view == ViewMode::QuickMenu && m.preQuickView == ViewMode::SubList)) {
            if (m.viewingTools) { curIdx = m.toolsIdx; total = (int)m.tools.size(); }
            else if (m.activeConsoleIdx >= 0 && m.activeConsoleIdx < (int)m.consoles.size()) {
                curIdx = m.consoles[m.activeConsoleIdx].selectedIdx;
                total = (int)m.consoles[m.activeConsoleIdx].entries.size();
            }
        } else {
            switch (m.tab) {
                case MainTab::Favorites: curIdx = m.favIdx; total = (int)m.favorites.size(); break;
                case MainTab::Recents:   curIdx = m.recIdx; total = (int)m.recents.size(); break;
                case MainTab::Consoles:  curIdx = m.consoleIdx; total = (int)m.consoles.size(); break;
                case MainTab::Apps:      curIdx = m.appIdx; total = (int)m.apps.size(); break;
                case MainTab::System:    curIdx = m.sysIdx; total = (int)m.system.size(); break;
                default: break;
            }
        }

        int countW = 0;
        if (total > 0) {
            std::string countStr = std::to_string(curIdx + 1) + "/" + std::to_string(total);
            countW = texts->width(tabFont, countStr, kGrey);
            texts->draw(tabFont, countStr, batPillX - 10 - countW, 14, kGrey);
        }

        int leftMaxX = batPillX - 18 - countW;

        if (m.view == ViewMode::SubList ||
            (m.view == ViewMode::QuickMenu && m.preQuickView == ViewMode::SubList)) {
            std::string breadcrumb = m.viewingTools
                ? (translateBuiltIn(lang_, "System") + "  >  " + translateBuiltIn(lang_, "Tools"))
                : (translateBuiltIn(lang_, "Consoles") + "  >  " +
                   (m.activeConsoleIdx >= 0 ? m.consoles[m.activeConsoleIdx].displayName : ""));
            if (titleFont) {
                texts->draw(titleFont, breadcrumb, kTextMargin, 11, accent_, leftMaxX - kTextMargin);
            }
            return;
        }

        const char* tabKeys[5] = {"Favorites", "Recents", "Consoles", "Apps", "System"};
        int px = kTextMargin;
        for (int i = 0; i < 5; ++i) {
            bool active = ((int)m.tab == i);
            std::string label = translateBuiltIn(lang_, tabKeys[i]);
            SDL_Color fg = active ? kBlack : kGrey;
            int tw = texts->width(tabFont, label, fg);
            int pw = tw + 16;
            if (px + pw > leftMaxX) break;
            SDL_Rect pill{px, 9, pw, 28};
            SDL_SetRenderDrawColor(renderer, active ? accent_.r : kTile.r,
                                             active ? accent_.g : kTile.g,
                                             active ? accent_.b : kTile.b, 255);
            SDL_RenderFillRect(renderer, &pill);
            texts->draw(tabFont, label, px + 8, 14, fg);
            px += pw + 6;
        }
    }

    void drawBottomBar(const Model& m) {
        SDL_Rect bottomBar{0, kScreenH - kBottomBarH, kScreenW, kBottomBarH};
        SDL_SetRenderDrawColor(renderer, kSurface.r, kSurface.g, kSurface.b, kSurface.a);
        SDL_RenderFillRect(renderer, &bottomBar);
        SDL_SetRenderDrawColor(renderer, kTile.r, kTile.g, kTile.b, kTile.a);
        SDL_RenderDrawLine(renderer, 0, kScreenH - kBottomBarH, kScreenW, kScreenH - kBottomBarH);

        const int maxW = kScreenW - 2 * kTextMargin;
        std::string title, desc;
        if (const ConsoleGroup* cg = m.selectedConsole()) {
            title = cg->displayName;
            desc = cg->displayDescription;
        } else if (const Entry* e = m.selected()) {
            title = e->displayName;
            desc = e->displayDescription;
        }

        if (!title.empty() && uiFont) {
            std::string line = desc.empty() ? title : (title + "  -  " + desc);
            texts->draw(uiFont, line, kTextMargin, kScreenH - kBottomBarH + 8, kWhite, maxW);
        }

        const std::string& hints = (m.view == ViewMode::QuickMenu) ? hintsQuick_
                                 : (m.view == ViewMode::SubList)   ? hintsList_
                                                                   : hintsTop_;
        if (badgeFont) {
            texts->draw(badgeFont, hints, kTextMargin, kScreenH - 22, accent_, maxW);
        }
    }

    void drawQuickMenu(const Model& m, const std::vector<std::string>& items) {
        SDL_Rect dim{0, 0, kScreenW, kScreenH};
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 175);
        SDL_RenderFillRect(renderer, &dim);

        const int boxW = 340;
        const int rowH = 40;
        const int headerH = 44;
        const int boxH = headerH + (int)items.size() * rowH + 14;
        const int boxX = (kScreenW - boxW) / 2;
        const int boxY = (kScreenH - boxH) / 2;

        SDL_Rect box{boxX, boxY, boxW, boxH};
        SDL_SetRenderDrawColor(renderer, kSurface.r, kSurface.g, kSurface.b, 255);
        SDL_RenderFillRect(renderer, &box);
        SDL_SetRenderDrawColor(renderer, accent_.r, accent_.g, accent_.b, 255);
        SDL_RenderDrawRect(renderer, &box);

        if (titleFont) {
            std::string hdr = translateBuiltIn(lang_, "Quick Menu");
            int hw = texts->width(titleFont, hdr, accent_);
            texts->draw(titleFont, hdr, boxX + (boxW - hw) / 2, boxY + 10, accent_);
        }
        SDL_SetRenderDrawColor(renderer, kTile.r, kTile.g, kTile.b, 255);
        SDL_RenderDrawLine(renderer, boxX + 12, boxY + headerH - 2, boxX + boxW - 12, boxY + headerH - 2);

        for (int i = 0; i < (int)items.size(); ++i) {
            int ry = boxY + headerH + 6 + i * rowH;
            bool sel = (i == m.quickIdx);
            SDL_Rect r{boxX + 12, ry, boxW - 24, rowH - 6};
            SDL_SetRenderDrawColor(renderer, sel ? accent_.r : kTile.r,
                                             sel ? accent_.g : kTile.g,
                                             sel ? accent_.b : kTile.b, 255);
            SDL_RenderFillRect(renderer, &r);
            if (uiFont) {
                texts->draw(uiFont, items[i], r.x + 14, r.y + 7, sel ? kBlack : kWhite, r.w - 28);
            }
        }
    }
};

enum class Action {
    None, Up, Down, Left, Right,
    PrevTab, NextTab, NextTabCycle,
    Confirm, Back, Favorite, QuickMenu, OpenSettings
};

static Action actionFromKey(SDL_Keycode k) {
    switch (k) {
        case SDLK_UP:       return Action::Up;
        case SDLK_DOWN:     return Action::Down;
        case SDLK_LEFT:     return Action::Left;
        case SDLK_RIGHT:    return Action::Right;
        case SDLK_PAGEUP:   return Action::PrevTab;
        case SDLK_PAGEDOWN: return Action::NextTab;
        case SDLK_TAB:      return Action::NextTabCycle;
        case SDLK_RETURN:   return Action::Confirm;
        case SDLK_BACKSPACE:return Action::Back;
        case SDLK_y:        return Action::Favorite;
        case SDLK_m:        return Action::QuickMenu;
        case SDLK_ESCAPE:   return Action::OpenSettings;
        default:            return Action::None;
    }
}

static Action actionFromButton(Uint8 b) {
    switch (b) {
        case SDL_CONTROLLER_BUTTON_DPAD_UP:       return Action::Up;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:     return Action::Down;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:     return Action::Left;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:    return Action::Right;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:  return Action::PrevTab;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return Action::NextTab;
        case SDL_CONTROLLER_BUTTON_X:             return Action::NextTabCycle;
        case SDL_CONTROLLER_BUTTON_A:             return Action::Confirm;
        case SDL_CONTROLLER_BUTTON_B:             return Action::Back;
        case SDL_CONTROLLER_BUTTON_Y:             return Action::Favorite;
        case SDL_CONTROLLER_BUTTON_START:         return Action::QuickMenu;
        case SDL_CONTROLLER_BUTTON_BACK:          return Action::OpenSettings;
        default:                                  return Action::None;
    }
}

static bool isDirection(Action a) {
    return a == Action::Up || a == Action::Down || a == Action::Left || a == Action::Right
        || a == Action::PrevTab || a == Action::NextTab;
}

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

static void moveGrid(int& idx, int count, int dx, int dy) {
    if (count <= 0) { idx = 0; return; }
    int next = idx + dx + dy * kGridCols;
    idx = std::clamp(next, 0, count - 1);
}

static void moveList(int& idx, int count, int delta) {
    if (count <= 0) { idx = 0; return; }
    idx = std::clamp(idx + delta, 0, count - 1);
}

int main() {
    std::signal(SIGUSR1, onSigUsr1);

    std::string lang = readSavedLanguage();

    Model model;
    loadCatalog(model, lang);
    model.autoStartId = readAutoStartId();
    restoreCursorState(model);

    Ui ui(lang, readSavedAccentColor());
    if (!ui.ok()) return 1;

    std::vector<std::string> quickItems = {
        translateBuiltIn(lang, "System Settings"),
        translateBuiltIn(lang, "Toggle Autolaunch"),
        translateBuiltIn(lang, "Reload Catalog"),
        translateBuiltIn(lang, "Reboot"),
        translateBuiltIn(lang, "Power Off")
    };

    SDL_GameController* pad = nullptr;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) { pad = SDL_GameControllerOpen(i); break; }
    }

    bool running = true;
    bool dirty = true;
    BatteryInfo shownBattery = readBattery();
    Uint32 lastBatteryCheck = SDL_GetTicks();
    Action held = Action::None;
    Uint32 nextRepeat = 0;
    int stickX = 0, stickY = 0;
    Action stickDir = Action::None;

    auto reloadAll = [&]() {
        saveCursorState(model, model.selected());
        lang = readSavedLanguage();
        ui.setAccentColor(readSavedAccentColor());
        loadCatalog(model, lang);
        model.autoStartId = readAutoStartId();
        quickItems = {
            translateBuiltIn(lang, "System Settings"),
            translateBuiltIn(lang, "Toggle Autolaunch"),
            translateBuiltIn(lang, "Reload Catalog"),
            translateBuiltIn(lang, "Reboot"),
            translateBuiltIn(lang, "Power Off")
        };
        dirty = true;
    };

    auto openSystemEntry = [&](const std::string& name) {
        for (const auto& e : model.system) {
            if (!e.isFolder && e.name == name) {
                launchEntry(model, e);
                return;
            }
        }
    };

    while (running) {
        if (dirty) {
            ui.render(model, shownBattery, quickItems);
            dirty = false;
        }

        Uint32 now = SDL_GetTicks();
        int timeout = (int)std::max<Sint32>(0, (Sint32)(lastBatteryCheck + kBatteryPollMs - now));
        timeout = std::min(timeout, 1000);
        if (held != Action::None) {
            timeout = std::min(timeout, (int)std::max<Sint32>(0, (Sint32)(nextRepeat - now)));
        }

        SDL_Event ev;
        if (!waitEvent(&ev, timeout)) {
            if (g_reloadRequested) {
                g_reloadRequested = 0;
                reloadAll();
                continue;
            }
            now = SDL_GetTicks();
            if (held != Action::None && (Sint32)(now - nextRepeat) >= 0) {
                ev.type = SDL_USEREVENT;
                nextRepeat = now + kRepeatRateMs;
            } else if ((Sint32)(now - lastBatteryCheck) >= (Sint32)kBatteryPollMs) {
                lastBatteryCheck = now;
                BatteryInfo b = readBattery();
                if (b != shownBattery) {
                    shownBattery = b;
                    dirty = true;
                }
                continue;
            } else {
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
                        if (held == stickDir) held = Action::None;
                        stickDir = dir;
                        action = dir;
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

            if (action == Action::None) continue;

            if (model.view == ViewMode::QuickMenu) {
                switch (action) {
                    case Action::Up:   moveList(model.quickIdx, (int)quickItems.size(), -1); break;
                    case Action::Down: moveList(model.quickIdx, (int)quickItems.size(),  1); break;
                    case Action::Back:
                    case Action::QuickMenu:
                        model.view = model.preQuickView;
                        break;
                    case Action::Confirm:
                        held = Action::None;
                        model.view = model.preQuickView;
                        if (model.quickIdx == 0)      openSystemEntry("System Settings");
                        else if (model.quickIdx == 1) toggleAutoStart(model);
                        else if (model.quickIdx == 2) reloadAll();
                        else if (model.quickIdx == 3) openSystemEntry("Reboot");
                        else if (model.quickIdx == 4) openSystemEntry("Power Off");
                        break;
                    default: break;
                }
                dirty = true;
                continue;
            }

            if (action == Action::QuickMenu) {
                held = Action::None;
                model.preQuickView = model.view;
                model.quickIdx = 0;
                model.view = ViewMode::QuickMenu;
                dirty = true;
                continue;
            }

            if (action == Action::OpenSettings) {
                held = Action::None;
                openSystemEntry("System Settings");
                dirty = true;
                continue;
            }

            if (model.view == ViewMode::SubList) {
                int& idx = model.viewingTools ? model.toolsIdx
                                              : model.consoles[model.activeConsoleIdx].selectedIdx;
                int count = model.viewingTools ? (int)model.tools.size()
                                               : (int)model.consoles[model.activeConsoleIdx].entries.size();
                switch (action) {
                    case Action::Up:      moveList(idx, count, -1); break;
                    case Action::Down:    moveList(idx, count,  1); break;
                    case Action::Left:
                    case Action::PrevTab: moveList(idx, count, -kListVisibleRows); break;
                    case Action::Right:
                    case Action::NextTab: moveList(idx, count,  kListVisibleRows); break;
                    case Action::Back:
                        held = Action::None;
                        model.view = ViewMode::TopLevel;
                        model.viewingTools = false;
                        break;
                    case Action::Favorite:
                        toggleFavorite(model);
                        break;
                    case Action::Confirm:
                        held = Action::None;
                        if (const Entry* e = model.selected()) launchEntry(model, *e);
                        break;
                    default: break;
                }
                dirty = true;
                continue;
            }

            // ViewMode::TopLevel
            switch (action) {
                case Action::PrevTab:
                    model.tab = (MainTab)(((int)model.tab + (int)MainTab::Count - 1) % (int)MainTab::Count);
                    break;
                case Action::NextTab:
                case Action::NextTabCycle:
                    model.tab = (MainTab)(((int)model.tab + 1) % (int)MainTab::Count);
                    break;
                case Action::Up:
                case Action::Down:
                case Action::Left:
                case Action::Right: {
                    int dx = (action == Action::Left) ? -1 : (action == Action::Right ? 1 : 0);
                    int dy = (action == Action::Up)   ? -1 : (action == Action::Down  ? 1 : 0);
                    if (model.tab == MainTab::Favorites) {
                        int delta = dy != 0 ? dy : dx * kListVisibleRows;
                        moveList(model.favIdx, (int)model.favorites.size(), delta);
                    } else if (model.tab == MainTab::Recents) {
                        int delta = dy != 0 ? dy : dx * kListVisibleRows;
                        moveList(model.recIdx, (int)model.recents.size(), delta);
                    } else if (model.tab == MainTab::Consoles) {
                        moveGrid(model.consoleIdx, (int)model.consoles.size(), dx, dy);
                    } else if (model.tab == MainTab::Apps) {
                        moveGrid(model.appIdx, (int)model.apps.size(), dx, dy);
                    } else if (model.tab == MainTab::System) {
                        moveGrid(model.sysIdx, (int)model.system.size(), dx, dy);
                    }
                    break;
                }
                case Action::Favorite:
                    toggleFavorite(model);
                    break;
                case Action::Confirm:
                    held = Action::None;
                    if (model.tab == MainTab::Consoles) {
                        if (const ConsoleGroup* cg = model.selectedConsole()) {
                            (void)cg;
                            model.activeConsoleIdx = model.consoleIdx;
                            model.viewingTools = false;
                            model.view = ViewMode::SubList;
                        }
                    } else if (const Entry* e = model.selected()) {
                        if (e->isFolder && e->folderKey == "Tools") {
                            model.viewingTools = true;
                            model.view = ViewMode::SubList;
                        } else {
                            launchEntry(model, *e);
                        }
                    }
                    break;
                default: break;
            }
            dirty = true;
        } while (running && SDL_PollEvent(&ev));
    }

    if (pad) SDL_GameControllerClose(pad);
    return 0;
}
