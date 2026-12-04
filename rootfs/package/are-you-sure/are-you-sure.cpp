#include <SDL2/SDL.h>
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"
#include <cstdlib>
#include <iostream>
#include <string>
#include <array>
#include <cstdio>
#include <fstream>
#include <sys/wait.h>

struct PromptStrings {
    const char* code;
    const char* cancel;
    const char* accept;
    const char* close;
    const char* cmd_failed;
    const char* no_output;
    const char* msg_reboot;
    const char* msg_poweroff;
};

static const std::array<PromptStrings, 10> kPromptStrings = {{
    {"zh", u8"取消", u8"确认", u8"关闭", u8"命令执行失败 (退出码: %d)", u8"无输出。",
     u8"确定要重启设备吗？", u8"确定要关闭设备吗？"},
    {"es", u8"Cancelar", u8"Aceptar", u8"Cerrar", u8"Error en el comando (Código: %d)", u8"Sin salida.",
     u8"¿Seguro que quieres reiniciar el dispositivo?", u8"¿Seguro que quieres apagar el dispositivo?"},
    {"en", u8"Cancel", u8"Accept", u8"Close", u8"Command Failed (Exit Code: %d)", u8"No output returned.",
     u8"Are you sure you want to reboot the device?", u8"Are you sure you want to power off the device?"},
    {"fr", u8"Annuler", u8"Accepter", u8"Fermer", u8"Échec de la commande (Code : %d)", u8"Aucune sortie.",
     u8"Voulez-vous vraiment redémarrer l'appareil ?", u8"Voulez-vous vraiment éteindre l'appareil ?"},
    {"pt", u8"Cancelar", u8"Aceitar", u8"Fechar", u8"Falha no comando (Código: %d)", u8"Nenhuma saída retornada.",
     u8"Tem certeza que deseja reiniciar o dispositivo?", u8"Tem certeza que deseja desligar o dispositivo?"},
    {"ru", u8"Отмена", u8"Принять", u8"Закрыть", u8"Ошибка команды (код: %d)", u8"Нет вывода.",
     u8"Вы уверены, что хотите перезагрузить устройство?", u8"Вы уверены, что хотите выключить устройство?"},
    {"id", u8"Batal", u8"Terima", u8"Tutup", u8"Perintah gagal (Kode keluar: %d)", u8"Tidak ada keluaran.",
     u8"Apakah Anda yakin ingin memulai ulang perangkat?", u8"Apakah Anda yakin ingin mematikan perangkat?"},
    {"de", u8"Abbrechen", u8"Akzeptieren", u8"Schließen", u8"Befehl fehlgeschlagen (Code: %d)", u8"Keine Ausgabe.",
     u8"Möchten Sie das Gerät wirklich neu starten?", u8"Möchten Sie das Gerät wirklich ausschalten?"},
    {"ja", u8"キャンセル", u8"同意する", u8"閉じる", u8"コマンド失敗 (終了コード: %d)", u8"出力はありません。",
     u8"デバイスを再起動してもよろしいですか？", u8"デバイスの電源を切ってもよろしいですか？"},
    {"sw", u8"Ghairi", u8"Kubali", u8"Funga", u8"Amri imeshindwa (Msimbo: %d)", u8"Hakuna matokeo.",
     u8"Una uhakika unataka kuanzisha upya kifaa?", u8"Una uhakika unataka kuzima kifaa?"}
}};

static const PromptStrings& get_prompt_strings() {
    std::ifstream file("/etc/player-flags/language");
    std::string code;
    if (file.is_open() && (file >> code)) {
        for (size_t i = 0; i < kPromptStrings.size(); ++i) {
            if (code == kPromptStrings[i].code) return kPromptStrings[i];
        }
    }
    return kPromptStrings[2]; // "en"
}

static const char* translate_message(const char* msg, const PromptStrings& tr) {
    std::string m(msg);
    if (m == "Are you sure you want to reboot the device?") return tr.msg_reboot;
    if (m == "Are you sure you want to power off the device?") return tr.msg_poweroff;
    return msg;
}

// Helper to execute a command, capture its stdout/stderr, and return the exit code
std::string ExecuteCommand(const char* cmd, int& out_exit_code) {
    // Append 2>&1 to capture stderr in the same stream as stdout
    std::string full_cmd = std::string(cmd) + " 2>&1";

    std::array<char, 128> buffer;
    std::string result;

    FILE* pipe = popen(full_cmd.c_str(), "r");
    if (!pipe) {
        out_exit_code = -1;
        return "popen() failed to execute command.";
    }

    while (fgets(buffer.data(), buffer.size(), pipe) != nullptr) {
        result += buffer.data();
    }

    int status = pclose(pipe);

    if (WIFEXITED(status)) {
        out_exit_code = WEXITSTATUS(status);
    } else {
        out_exit_code = -1; // Process terminated abnormally
    }

    return result;
}

enum class AppState {
    Prompt,
    Error
};

static ImVec4 read_accent_color() {
    std::ifstream file("/etc/player-flags/theme_color");
    std::string key;
    if (file.is_open() && (file >> key)) {
        if (key == "white")  return ImVec4(0.961f, 0.965f, 0.980f, 1.00f);
        if (key == "purple") return ImVec4(0.702f, 0.533f, 1.000f, 1.00f);
        if (key == "blue")   return ImVec4(0.302f, 0.651f, 1.000f, 1.00f);
        if (key == "green")  return ImVec4(0.298f, 0.851f, 0.451f, 1.00f);
        if (key == "red")    return ImVec4(1.000f, 0.361f, 0.424f, 1.00f);
    }
    return ImVec4(1.000f, 0.804f, 0.235f, 1.00f);
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: are-you-sure \"<Message>\" \"<command>\"" << std::endl;
        return -1;
    }

    const char* message = argv[1];
    const char* command = argv[2];

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        return -1;
    }

    SDL_Window* window = SDL_CreateWindow("Are You Sure?",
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

    const ImVec4 accent = read_accent_color();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.FrameRounding = 6.0f;
    style.WindowPadding = ImVec2(24.0f, 20.0f);
    style.Colors[ImGuiCol_WindowBg]      = ImVec4(0.086f, 0.090f, 0.110f, 1.00f); // #16171C
    style.Colors[ImGuiCol_ChildBg]       = ImVec4(0.137f, 0.145f, 0.176f, 1.00f); // #23252D
    style.Colors[ImGuiCol_Button]        = ImVec4(0.165f, 0.173f, 0.212f, 1.00f); // #2A2C36
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(accent.x * 0.34f, accent.y * 0.34f, accent.z * 0.34f, 1.00f);
    style.Colors[ImGuiCol_ButtonActive]  = ImVec4(accent.x, accent.y, accent.z, 0.90f);

    SDL_GameController* controller = nullptr;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            controller = SDL_GameControllerOpen(i);
            if (controller) break;
        }
    }

    const PromptStrings& tr = get_prompt_strings();
    const char* display_message = translate_message(message, tr);

    AppState state = AppState::Prompt;
    std::string errorOutput = "";
    int exitCode = 0;

    bool running = true;
    while (running) {
        SDL_Event event;

        if (SDL_WaitEvent(&event)) {
            do {
                ImGui_ImplSDL2_ProcessEvent(&event);
                if (event.type == SDL_QUIT) {
                    running = false;
                } else if (event.type == SDL_CONTROLLERBUTTONDOWN && event.cbutton.button == SDL_CONTROLLER_BUTTON_B) {
                    running = false;
                } else if (event.type == SDL_KEYDOWN && !event.key.repeat && event.key.keysym.sym == SDLK_ESCAPE) {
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

        ImGui::Begin("Are You Sure?", nullptr, window_flags);
        ImVec2 windowSize = ImGui::GetWindowSize();

        if (state == AppState::Prompt) {
            ImVec2 textSize = ImGui::CalcTextSize(display_message);
            float maxTextW = windowSize.x - 40.0f;
            if (textSize.x <= maxTextW) {
                ImGui::SetCursorPos(ImVec2((windowSize.x - textSize.x) * 0.5f, windowSize.y * 0.4f));
                ImGui::Text("%s", display_message);
            } else {
                ImGui::SetCursorPos(ImVec2(20.0f, windowSize.y * 0.35f));
                ImGui::PushTextWrapPos(windowSize.x - 20.0f);
                ImGui::TextWrapped("%s", display_message);
                ImGui::PopTextWrapPos();
            }

            float buttonWidth = 140.0f;
            float buttonHeight = 50.0f;
            float spacing = 40.0f;
            float totalButtonWidth = (buttonWidth * 2) + spacing;

            ImGui::SetCursorPos(ImVec2((windowSize.x - totalButtonWidth) * 0.5f, windowSize.y * 0.6f));

            if (ImGui::IsWindowAppearing()) {
                ImGui::SetKeyboardFocusHere();
            }

            if (ImGui::Button(tr.cancel, ImVec2(buttonWidth, buttonHeight))) {
                running = false;
            }

            ImGui::SameLine(0.0f, spacing);

            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(accent.x, accent.y, accent.z, 0.90f));
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.06f, 0.06f, 0.08f, 1.00f));
            if (ImGui::Button(tr.accept, ImVec2(buttonWidth, buttonHeight))) {
                errorOutput = ExecuteCommand(command, exitCode);

                if (exitCode != 0) {
                    state = AppState::Error;
                } else {
                    running = false;
                }
            }
            ImGui::PopStyleColor(2);
        }
        else if (state == AppState::Error) {
            float buttonWidth = 140.0f;
            float buttonHeight = 50.0f;

            ImGui::Text(tr.cmd_failed, exitCode);
            ImGui::Separator();

            // Create a scrollable child region for the error text in case it's long
            ImGui::BeginChild("ErrorTextRegion", ImVec2(0, windowSize.y - buttonHeight - 60.0f), true);
            if (errorOutput.empty()) {
                ImGui::TextWrapped("%s", tr.no_output);
            } else {
                ImGui::TextWrapped("%s", errorOutput.c_str());
            }
            ImGui::EndChild();

            ImGui::SetCursorPos(ImVec2((windowSize.x - buttonWidth) * 0.5f, windowSize.y - buttonHeight - 10.0f));

            if (ImGui::IsWindowAppearing()) {
                ImGui::SetKeyboardFocusHere();
            }

            if (ImGui::Button(tr.close, ImVec2(buttonWidth, buttonHeight))) {
                running = false;
            }
        }

        ImGui::End();

        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 22, 23, 28, 255);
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
