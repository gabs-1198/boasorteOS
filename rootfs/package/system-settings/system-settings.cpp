#include <SDL2/SDL.h>
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <vector>
#include <fcntl.h>
#include <unistd.h>
#include <sys/statvfs.h>
#include <sys/sysinfo.h>
#include <alsa/asoundlib.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <cstdlib>
#include <string>
#include <array>

struct SettingsStrings {
    const char* code;
    const char* display_name;
    const char* title;
    const char* sec_language;
    const char* lbl_language;
    const char* sec_display;
    const char* lbl_brightness;
    const char* sec_audio;
    const char* lbl_volume;
    const char* lbl_mute;
    const char* lbl_speaker;
    const char* lbl_headphones;
    const char* sec_usb;
    const char* lbl_mtp;
    const char* lbl_network;
    const char* lbl_internet_share;
    const char* lbl_internet_ip;
    const char* sec_sysinfo;
    const char* lbl_cpu_ram;
    const char* lbl_not_mounted;
    const char* lbl_gb_free;
    const char* btn_exit;
};

static const std::array<SettingsStrings, 10> kStrings = {{
    {
        "zh", u8"汉语",
        u8"boasorteOS - 系统设置",
        u8"语言", u8"系统语言",
        u8"显示", u8"亮度",
        u8"音频设置", u8"主音量", u8"全局静音", u8"扬声器", u8"耳机",
        u8"USB", u8"文件传输 (MTP)", u8"网络", u8"网络: 请共享电脑的网络连接", u8"网络: %s",
        u8"系统信息", u8"CPU 温度: %s   |   内存: %s", u8"未挂载", u8"%.2f / %.2f GB 可用",
        u8"退出应用"
    },
    {
        "es", u8"Español",
        u8"boasorteOS - Ajustes del Sistema",
        u8"Idioma", u8"Idioma del sistema",
        u8"Pantalla", u8"Brillo",
        u8"Ajustes de Audio", u8"Volumen Principal", u8"Silencio Global", u8"Altavoz", u8"Auriculares",
        u8"USB", u8"Archivos (MTP)", u8"Red", u8"Internet: comparte la conexión del PC", u8"Internet: %s",
        u8"Información del Sistema", u8"Temp CPU: %s   |   RAM: %s", u8"No montado", u8"%.2f / %.2f GB libres",
        u8"Salir"
    },
    {
        "en", u8"English",
        u8"boasorteOS - System Settings",
        u8"Language", u8"System Language",
        u8"Display", u8"Brightness",
        u8"Audio Settings", u8"Master Volume", u8"Global Mute", u8"Speaker", u8"Headphones",
        u8"USB", u8"Files (MTP)", u8"Network", u8"Internet: share the PC's connection", u8"Internet: %s",
        u8"System Info", u8"CPU Temp: %s   |   RAM: %s", u8"Not mounted", u8"%.2f / %.2f GB free",
        u8"Exit Application"
    },
    {
        "fr", u8"Français",
        u8"boasorteOS - Paramètres Système",
        u8"Langue", u8"Langue du système",
        u8"Affichage", u8"Luminosité",
        u8"Paramètres Audio", u8"Volume Principal", u8"Muet Global", u8"Haut-parleur", u8"Écouteurs",
        u8"USB", u8"Fichiers (MTP)", u8"Réseau", u8"Internet : partagez la connexion du PC", u8"Internet : %s",
        u8"Infos Système", u8"Temp CPU : %s   |   RAM : %s", u8"Non monté", u8"%.2f / %.2f Go libres",
        u8"Quitter"
    },
    {
        "pt", u8"Português",
        u8"boasorteOS - Configurações do Sistema",
        u8"Idioma", u8"Idioma do Sistema",
        u8"Tela", u8"Brilho",
        u8"Configurações de Áudio", u8"Volume Principal", u8"Mudo Global", u8"Alto-falante", u8"Fones de Ouvido",
        u8"USB", u8"Arquivos (MTP)", u8"Rede", u8"Internet: compartilhe a conexão do PC", u8"Internet: %s",
        u8"Informações do Sistema", u8"Temp CPU: %s   |   RAM: %s", u8"Não montado", u8"%.2f / %.2f GB livres",
        u8"Sair"
    },
    {
        "ru", u8"Русский",
        u8"boasorteOS - Настройки системы",
        u8"Язык", u8"Язык системы",
        u8"Экран", u8"Яркость",
        u8"Настройки звука", u8"Общая громкость", u8"Без звука", u8"Динамик", u8"Наушники",
        u8"USB", u8"Файлы (MTP)", u8"Сеть", u8"Интернет: раздайте сеть с ПК", u8"Интернет: %s",
        u8"О системе", u8"Темп. CPU: %s   |   ОЗУ: %s", u8"Не смонтировано", u8"%.2f / %.2f ГБ свободно",
        u8"Выход"
    },
    {
        "id", u8"Bahasa Indonesia",
        u8"boasorteOS - Pengaturan Sistem",
        u8"Bahasa", u8"Bahasa Sistem",
        u8"Tampilan", u8"Kecerahan",
        u8"Pengaturan Audio", u8"Volume Utama", u8"Bisukan Semua", u8"Speaker", u8"Headphone",
        u8"USB", u8"Berkas (MTP)", u8"Jaringan", u8"Internet: bagikan koneksi PC", u8"Internet: %s",
        u8"Info Sistem", u8"Suhu CPU: %s   |   RAM: %s", u8"Tidak terpasang", u8"%.2f / %.2f GB bebas",
        u8"Keluar"
    },
    {
        "de", u8"Deutsch",
        u8"boasorteOS - Systemeinstellungen",
        u8"Sprache", u8"Systemsprache",
        u8"Anzeige", u8"Helligkeit",
        u8"Audioeinstellungen", u8"Gesamtlautstärke", u8"Stummschalten", u8"Lautsprecher", u8"Kopfhörer",
        u8"USB", u8"Dateien (MTP)", u8"Netzwerk", u8"Internet: PC-Verbindung teilen", u8"Internet: %s",
        u8"Systeminfo", u8"CPU-Temp: %s   |   RAM: %s", u8"Nicht eingehängt", u8"%.2f / %.2f GB frei",
        u8"Beenden"
    },
    {
        "ja", u8"日本語",
        u8"boasorteOS - システム設定",
        u8"言語", u8"システム言語",
        u8"ディスプレイ", u8"明るさ",
        u8"オーディオ設定", u8"マスター音量", u8"全体ミュート", u8"スピーカー", u8"ヘッドホン",
        u8"USB", u8"ファイル (MTP)", u8"ネットワーク", u8"インターネット: PCの接続を共有", u8"インターネット: %s",
        u8"システム情報", u8"CPU温度: %s   |   RAM: %s", u8"未マウント", u8"%.2f / %.2f GB 空き",
        u8"終了"
    },
    {
        "sw", u8"Kiswahili",
        u8"boasorteOS - Mipangilio ya Mfumo",
        u8"Lugha", u8"Lugha ya Mfumo",
        u8"Onyesho", u8"Mwangaza",
        u8"Mipangilio ya Sauti", u8"Sauti Kuu", u8"Nyamazisha", u8"Spika", u8"Vipokea Sauti",
        u8"USB", u8"Faili (MTP)", u8"Mtandao", u8"Intaneti: shiriki muunganisho wa PC", u8"Intaneti: %s",
        u8"Taarifa za Mfumo", u8"Joto la CPU: %s   |   RAM: %s", u8"Haijapachikwa", u8"%.2f / %.2f GB wazi",
        u8"Toka"
    }
}};

int get_saved_language_index() {
    std::ifstream file("/etc/player-flags/language");
    std::string code;
    if (file.is_open() && (file >> code)) {
        for (size_t i = 0; i < kStrings.size(); ++i) {
            if (code == kStrings[i].code) return static_cast<int>(i);
        }
    }
    return 2; // "en"
}

void set_saved_language(const char* code) {
    std::string cmd = std::string("/usr/local/bin/language.sh set ") + code;
    std::system(cmd.c_str());
}

const char* ALSA_MIXER_NAME = "Headphone";
const char* ALSA_CARD = "GA36mbAudio";

int get_max_brightness() {
    std::ifstream file("/sys/class/backlight/backlight/max_brightness");
    int max_b = 10;
    if (file.is_open() && (file >> max_b) && max_b > 0) {
        return max_b;
    }
    return 10;
}

int get_brightness() {
    std::ifstream file("/sys/class/backlight/backlight/brightness");
    int b = 5;
    if (file.is_open() && (file >> b)) {
        return std::max(1, std::min(b, get_max_brightness()));
    }
    return 5;
}
void set_brightness(int brightness) {
    std::ofstream file("/sys/class/backlight/backlight/brightness");
    if (file.is_open()) {
        file << brightness;
    }
}

bool get_audio_headphones() {
    FILE* p = popen("/usr/local/bin/audio-output.sh get 2>/dev/null", "r");
    if (!p) return false;
    char buf[32] = {};
    fgets(buf, sizeof(buf), p);
    pclose(p);
    return std::string(buf).find("headphones") != std::string::npos;
}

void set_audio_headphones(bool headphones) {
    system(headphones ? "doas /usr/local/bin/audio-output.sh headphones"
                      : "doas /usr/local/bin/audio-output.sh speaker");
}

std::string get_cpu_temp_str() {
    std::ifstream file("/sys/class/thermal/thermal_zone0/temp");
    int milli = 0;
    if (file.is_open() && (file >> milli)) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%.1f C", milli / 1000.0);
        return buf;
    }
    return "N/A";
}

std::string get_ram_usage_str() {
    struct sysinfo info;
    if (sysinfo(&info) != 0) return "N/A";
    unsigned long total_mb = (info.totalram * info.mem_unit) / (1024 * 1024);
    unsigned long free_mb = (info.freeram * info.mem_unit) / (1024 * 1024);
    unsigned long used_mb = total_mb > free_mb ? total_mb - free_mb : 0;
    char buf[64];
    snprintf(buf, sizeof(buf), "%lu / %lu MB", used_mb, total_mb);
    return buf;
}

std::string get_storage_free_str(const char* path, const SettingsStrings& s) {
    struct statvfs vfs;
    if (statvfs(path, &vfs) != 0) return s.lbl_not_mounted;
    double free_gb = (double)vfs.f_bavail * vfs.f_frsize / (1024.0 * 1024.0 * 1024.0);
    double total_gb = (double)vfs.f_blocks * vfs.f_frsize / (1024.0 * 1024.0 * 1024.0);
    char buf[64];
    snprintf(buf, sizeof(buf), s.lbl_gb_free, free_gb, total_gb);
    return buf;
}

// The USB data port: HOME over MTP, or a network adapter for SSH and the PC's shared internet (usb-mode.sh)
bool get_usb_network() {
    std::ifstream file("/etc/player-flags/usb-mode");
    std::string mode;
    return std::getline(file, mode) && mode == "network";
}
void set_usb_network(bool network) {
    system(network ? "doas /usr/local/bin/usb-mode.sh network" : "doas /usr/local/bin/usb-mode.sh mtp");
}
// The address a PC or phone sharing its internet handed out, next to the console's own 192.168.36.1
std::string get_usb_address() {
    std::string address;
    struct ifaddrs* list;
    if (getifaddrs(&list) != 0) return address;
    for (struct ifaddrs* a = list; a; a = a->ifa_next) {
        if (a->ifa_addr && a->ifa_addr->sa_family == AF_INET && std::string(a->ifa_name) == "usb0") {
            char buf[INET_ADDRSTRLEN];
            inet_ntop(AF_INET, &((struct sockaddr_in*)a->ifa_addr)->sin_addr, buf, sizeof(buf));
            if (std::string(buf) != "192.168.36.1") address = buf;
        }
    }
    freeifaddrs(list);
    return address;
}

long get_alsa_volume() {
    long min, max, vol = 0;
    snd_mixer_t *handle;
    snd_mixer_selem_id_t *sid;

    snd_mixer_open(&handle, 0);
    snd_mixer_attach(handle, ALSA_CARD);
    snd_mixer_selem_register(handle, NULL, NULL);
    snd_mixer_load(handle);

    snd_mixer_selem_id_alloca(&sid);
    snd_mixer_selem_id_set_index(sid, 0);
    snd_mixer_selem_id_set_name(sid, ALSA_MIXER_NAME);

    snd_mixer_elem_t* elem = snd_mixer_find_selem(handle, sid);
    if (elem) {
        snd_mixer_selem_get_playback_volume_range(elem, &min, &max);
        snd_mixer_selem_get_playback_volume(elem, SND_MIXER_SCHN_FRONT_LEFT, &vol);
        vol = (vol * 100) / max;
    }
    snd_mixer_close(handle);
    return vol;
}
void set_alsa_volume(long volume) {
    long min, max;
    snd_mixer_t *handle;
    snd_mixer_selem_id_t *sid;

    snd_mixer_open(&handle, 0);
    snd_mixer_attach(handle, ALSA_CARD);
    snd_mixer_selem_register(handle, NULL, NULL);
    snd_mixer_load(handle);

    snd_mixer_selem_id_alloca(&sid);
    snd_mixer_selem_id_set_index(sid, 0);
    snd_mixer_selem_id_set_name(sid, ALSA_MIXER_NAME);

    snd_mixer_elem_t* elem = snd_mixer_find_selem(handle, sid);
    if (elem) {
        snd_mixer_selem_get_playback_volume_range(elem, &min, &max);
        long scaled_vol = (volume * max) / 100;
        snd_mixer_selem_set_playback_volume_all(elem, scaled_vol);
    }
    snd_mixer_close(handle);
}
bool get_alsa_mute() {
    int switch_state = 1;
    snd_mixer_t *handle;
    snd_mixer_selem_id_t *sid;

    snd_mixer_open(&handle, 0);
    snd_mixer_attach(handle, ALSA_CARD);
    snd_mixer_selem_register(handle, NULL, NULL);
    snd_mixer_load(handle);

    snd_mixer_selem_id_alloca(&sid);
    snd_mixer_selem_id_set_index(sid, 0);
    snd_mixer_selem_id_set_name(sid, ALSA_MIXER_NAME);

    snd_mixer_elem_t* elem = snd_mixer_find_selem(handle, sid);
    if (elem && snd_mixer_selem_has_playback_switch(elem)) {
        snd_mixer_selem_get_playback_switch(elem, SND_MIXER_SCHN_FRONT_LEFT, &switch_state);
    }
    snd_mixer_close(handle);

    return (switch_state == 0); // 0 = muted, 1 = unmuted
}

void set_alsa_mute(bool mute) {
    snd_mixer_t *handle;
    snd_mixer_selem_id_t *sid;

    snd_mixer_open(&handle, 0);
    snd_mixer_attach(handle, ALSA_CARD);
    snd_mixer_selem_register(handle, NULL, NULL);
    snd_mixer_load(handle);

    snd_mixer_selem_id_alloca(&sid);
    snd_mixer_selem_id_set_index(sid, 0);
    snd_mixer_selem_id_set_name(sid, ALSA_MIXER_NAME);

    snd_mixer_elem_t* elem = snd_mixer_find_selem(handle, sid);
    if (elem && snd_mixer_selem_has_playback_switch(elem)) {
        snd_mixer_selem_set_playback_switch_all(elem, mute ? 0 : 1);
    }
    snd_mixer_close(handle);
}



void section_headear(const char* text) {
    float windowWidth = ImGui::GetWindowSize().x;
    float textWidth = ImGui::CalcTextSize(text).x;

    ImGui::SetCursorPosX((windowWidth - textWidth) * 0.5f);
    ImGui::Text("%s", text);
    ImGui::Separator();
    ImGui::Spacing();
}

int main(int argc, char* argv[]) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        return -1;
    }

    SDL_Window* window = SDL_CreateWindow("System Settings",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        640, 480, SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI);

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1,
        SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_ACCELERATED);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;

    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    {
        const char* baseFont = "/usr/share/fonts/NotoSans.ttf";
        const char* cjkFont  = "/usr/share/fonts/NotoSansSC.ttf";
        std::ifstream fBase(baseFont);
        if (fBase.good()) {
            ImFontConfig baseCfg;
            io.Fonts->AddFontFromFileTTF(baseFont, 20.0f, &baseCfg);
            std::ifstream fCjk(cjkFont);
            if (fCjk.good()) {
                ImFontConfig mergeCfg;
                mergeCfg.MergeMode = true;
                io.Fonts->AddFontFromFileTTF(cjkFont, 20.0f, &mergeCfg);
            }
            ImGui::GetStyle().FontScaleMain = 1.0f;
        } else {
            ImGui::GetStyle().FontScaleMain = 1.65f;
        }
    }

    ImGui_ImplSDL2_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer2_Init(renderer);

    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.FrameRounding = 6.0f;
    style.GrabRounding = 6.0f;
    style.ItemSpacing = ImVec2(10.0f, 8.0f);
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.09f, 0.09f, 0.11f, 1.00f);
    style.Colors[ImGuiCol_FrameBg] = ImVec4(0.18f, 0.18f, 0.21f, 1.00f);
    style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.28f, 0.28f, 0.32f, 1.00f);
    style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.35f, 0.32f, 0.18f, 1.00f);
    style.Colors[ImGuiCol_SliderGrab] = ImVec4(1.00f, 0.80f, 0.24f, 1.00f);
    style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(1.00f, 0.88f, 0.45f, 1.00f);
    style.Colors[ImGuiCol_CheckMark] = ImVec4(1.00f, 0.80f, 0.24f, 1.00f);
    style.Colors[ImGuiCol_Button] = ImVec4(0.22f, 0.22f, 0.26f, 1.00f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.34f, 0.30f, 0.16f, 1.00f);
    style.Colors[ImGuiCol_ButtonActive] = ImVec4(1.00f, 0.80f, 0.24f, 0.85f);

    SDL_GameController* controller = nullptr;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            controller = SDL_GameControllerOpen(i);
            if (controller) break;
        }
    }

    // Settings Values
    int lang_idx = get_saved_language_index();
    bool usb_network = get_usb_network();
    int max_brightness = get_max_brightness();
    int display_brightness = get_brightness();
    int current_volume = get_alsa_volume();
    bool current_mute = get_alsa_mute();
    bool audio_headphones = get_audio_headphones();


    bool running = true;
    while (running) {
        SDL_Event event;

        // Refresh every second when USB network is active or to keep System Info live
        if (SDL_WaitEventTimeout(&event, 1000)) {
            do {
                ImGui_ImplSDL2_ProcessEvent(&event);
                if (event.type == SDL_QUIT) {
                    running = false;
                }
            } while (SDL_PollEvent(&event));
        }

        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImGui::SetNextWindowSize(io.DisplaySize);
        ImGuiWindowFlags window_flags = ImGuiWindowFlags_NoDecoration |
                                        ImGuiWindowFlags_NoMove |
                                        ImGuiWindowFlags_NoSavedSettings;

        const SettingsStrings& tr = kStrings[lang_idx];

        ImGui::Begin("Settings", nullptr, window_flags);
        ImGui::Text("%s", tr.title);
        ImGui::Separator();
        ImGui::Spacing();

        section_headear(tr.sec_language);
        if (ImGui::BeginCombo(tr.lbl_language, tr.display_name)) {
            for (int i = 0; i < static_cast<int>(kStrings.size()); ++i) {
                const bool is_selected = (lang_idx == i);
                if (ImGui::Selectable(kStrings[i].display_name, is_selected)) {
                    lang_idx = i;
                    set_saved_language(kStrings[i].code);
                }
                if (is_selected) {
                    ImGui::SetItemDefaultFocus();
                }
            }
            ImGui::EndCombo();
        }

        section_headear(tr.sec_display);
        if (ImGui::SliderInt(tr.lbl_brightness, &display_brightness, 1, max_brightness)) {
            set_brightness(display_brightness);
        }

        section_headear(tr.sec_audio);
        if (ImGui::SliderInt(tr.lbl_volume, &current_volume, 0, 100)) {
            set_alsa_volume(current_volume);

            if (current_mute && current_volume > 0) {
                current_mute = false;
                set_alsa_mute(current_mute);
            }
        }

        if (ImGui::Checkbox(tr.lbl_mute, &current_mute)) {
            set_alsa_mute(current_mute);
        }
        ImGui::SameLine();
        if (ImGui::RadioButton(tr.lbl_speaker, !audio_headphones) && audio_headphones) {
            audio_headphones = false;
            set_audio_headphones(false);
        }
        ImGui::SameLine();
        if (ImGui::RadioButton(tr.lbl_headphones, audio_headphones) && !audio_headphones) {
            audio_headphones = true;
            set_audio_headphones(true);
        }

        section_headear(tr.sec_usb);
        if (ImGui::RadioButton(tr.lbl_mtp, !usb_network) && usb_network) {
            usb_network = false;
            set_usb_network(false);
        }
        ImGui::SameLine();
        if (ImGui::RadioButton(tr.lbl_network, usb_network) && !usb_network) {
            usb_network = true;
            set_usb_network(true);
        }
        if (usb_network) {
            ImGui::Text("SSH: root@192.168.36.1");
            std::string address = get_usb_address();
            if (address.empty()) {
                ImGui::Text("%s", tr.lbl_internet_share);
            } else {
                ImGui::Text(tr.lbl_internet_ip, address.c_str());
            }
        }

        section_headear(tr.sec_sysinfo);
        ImGui::Text(tr.lbl_cpu_ram, get_cpu_temp_str().c_str(), get_ram_usage_str().c_str());
        ImGui::Text("HOME: %s", get_storage_free_str("/home/player", tr).c_str());
        ImGui::Text("TF-2: %s", get_storage_free_str("/media/external", tr).c_str());

        ImGui::Spacing();
        if (ImGui::Button(tr.btn_exit)) {
            running = false;
        }

        ImGui::End();

        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 45, 45, 45, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);
    }

    if (controller) SDL_GameControllerClose(controller);

    ImGui_ImplSDLRenderer2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();

    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();

    return 0;
}
