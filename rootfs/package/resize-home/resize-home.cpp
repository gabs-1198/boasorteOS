#include <SDL2/SDL.h>
#include "imgui.h"
#include "imgui_impl_sdl2.h"
#include "imgui_impl_sdlrenderer2.h"

#include <array>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <string>

#include <fcntl.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace fs = std::filesystem;

namespace {

constexpr const char* kMountPoint = "/home/player";
constexpr const char* kLangFile = "/etc/player-flags/language";

struct ResizeStrings {
    const char* code;
    const char* title;
    const char* err_title;
    const char* okay;
    const char* rebooting;
    const char* reboot_wait;
    const char* are_you_sure;
    const char* confirm_body_fmt;
    const char* no_unused_head;
    const char* no_unused_body;
    const char* back;
    const char* do_it;
    const char* pending_head;
    const char* pending_body;
    const char* close;
    const char* cancel_req;
    const char* main_intro;
    const char* card_total;
    const char* home_part;
    const char* home_fs;
    const char* home_used;
    const char* home_free;
    const char* home_not_mounted;
    const char* unused_space;
    const char* last_attempt;
    const char* btn_resize;
    const char* btn_refresh;
    const char* err_sysfs;
    const char* err_flag;
    const char* err_remove_flag;
    const char* err_flag_missing;
    const char* err_reboot;
};

static const std::array<ResizeStrings, 10> kResizeStrings = {{
    {
        "zh",
        u8"调整 HOME 分区大小工具",
        u8"发生错误", u8"确定",
        u8"正在重启...", u8"设备正在重启，请稍候。",
        u8"确定吗？",
        u8"调整大小后您将获得 %s。此操作会备份文件、扩展分区以填满存储卡、重新格式化并恢复文件。设备将重启以执行此操作。",
        u8"提示：没有可回收的未分配空间。",
        u8"您可能不需要执行此操作，但运行它也是安全的。",
        u8"返回", u8"执行",
        u8"已安排在下次启动时调整大小。",
        u8"重启设备以应用更改。如果您未请求此操作，可以在下方取消。",
        u8"关闭", u8"取消调整请求",
        u8"此工具可将 HOME 分区调整为占用 microSD 卡上的所有剩余空间。",
        u8"microSD 卡总容量: ", u8"HOME 分区大小: ", u8"HOME 文件系统大小: ",
        u8"HOME 已用: ", u8"HOME 可用: ", u8"HOME 当前未挂载。",
        u8"卡上未分配空间: ", u8"上次调整结果: ",
        u8"调整 HOME 分区大小", u8"刷新",
        u8"无法从 sysfs 读取分区表信息。",
        u8"无法创建 resize-home 标志文件: ",
        u8"无法删除请求标志: ",
        u8"未找到请求标志（可能已被删除）。",
        u8"重启失败。此应用是否有权限运行 'doas reboot'？"
    },
    {
        "es",
        u8"Utilidad para Redimensionar HOME",
        u8"Algo salió mal", u8"Aceptar",
        u8"Reiniciando...", u8"Por favor espera mientras se reinicia el dispositivo.",
        u8"¿Estás seguro?",
        u8"Ganarás %s tras redimensionar. Esto respalda tus archivos, expande la partición para llenar la tarjeta, la formatea y restaura tus archivos. El dispositivo se reiniciará para hacerlo.",
        u8"Aviso: no queda espacio sin usar para reclamar.",
        u8"Probablemente no necesites hacer esto, pero es seguro ejecutarlo de todos modos.",
        u8"Atrás", u8"Hacerlo.",
        u8"Ya hay un redimensionamiento programado para el próximo inicio.",
        u8"Reinicia el dispositivo para aplicarlo. Si no lo solicitaste, puedes cancelar la solicitud abajo.",
        u8"Cerrar", u8"Cancelar Solicitud",
        u8"Esta utilidad redimensiona tu partición HOME para ocupar el espacio restante en tu tarjeta microSD.",
        u8"Tamaño total de microSD: ", u8"Tamaño de partición HOME: ", u8"Tamaño del sistema de archivos HOME: ",
        u8"HOME usado: ", u8"HOME libre: ", u8"HOME no está montado actualmente.",
        u8"Espacio sin usar en la tarjeta: ", u8"Último intento de redimensionar: ",
        u8"Redimensionar Partición HOME", u8"Actualizar",
        u8"No se pudo leer la tabla de particiones desde sysfs.",
        u8"No se pudo crear el archivo de solicitud: ",
        u8"No se pudo eliminar el archivo de solicitud: ",
        u8"No se encontró el archivo de solicitud (puede que ya haya sido eliminado).",
        u8"Error al reiniciar. ¿Tiene esta app permiso para ejecutar 'doas reboot'?"
    },
    {
        "en",
        u8"Resize HOME Partition Utility",
        u8"Something went wrong", u8"Okay",
        u8"Rebooting...", u8"Please wait while the device restarts.",
        u8"Are you sure?",
        u8"You will gain %s after resizing. This backs up your files, expands the partition to fill the card, reformats it, and restores your files. The device will reboot to do this.",
        u8"Heads up: there's no unused space left to reclaim.",
        u8"You probably don't need to do this, but it's safe to run anyway.",
        u8"Back", u8"Do It.",
        u8"A resize is already scheduled for the next boot.",
        u8"Reboot the device to apply it. If you didn't request this, you can cancel the request below.",
        u8"Close", u8"Cancel Resize Request",
        u8"This utility resizes your HOME partition to fill the remaining space on your microSD card.",
        u8"microSD card total size: ", u8"HOME partition size: ", u8"HOME filesystem size: ",
        u8"HOME used: ", u8"HOME free: ", u8"HOME is not currently mounted.",
        u8"Unused space on card: ", u8"Last resize attempt: ",
        u8"Resize HOME Partition", u8"Refresh",
        u8"Could not read partition table information from sysfs.",
        u8"Could not create resize-home flag file: ",
        u8"Could not remove request flag: ",
        u8"Request flag was not found (it may have already been removed).",
        u8"Failed to reboot. Does this app have permission to run 'doas reboot'?"
    },
    {
        "fr",
        u8"Utilitaire de redimensionnement HOME",
        u8"Une erreur est survenue", u8"OK",
        u8"Redémarrage...", u8"Veuillez patienter pendant le redémarrage de l'appareil.",
        u8"Êtes-vous sûr ?",
        u8"Vous gagnerez %s après le redimensionnement. Cela sauvegarde vos fichiers, étend la partition pour remplir la carte, la reformate et restaure vos fichiers. L'appareil va redémarrer.",
        u8"Attention : il n'y a plus d'espace inutilisé à récupérer.",
        u8"Vous n'avez probablement pas besoin de le faire, mais cela reste sans danger.",
        u8"Retour", u8"Exécuter",
        u8"Un redimensionnement est déjà prévu au prochain démarrage.",
        u8"Redémarrez l'appareil pour l'appliquer. Si vous ne l'avez pas demandé, vous pouvez annuler ci-dessous.",
        u8"Fermer", u8"Annuler la demande",
        u8"Cet utilitaire redimensionne votre partition HOME pour occuper l'espace restant sur votre carte microSD.",
        u8"Taille totale de la carte microSD : ", u8"Taille de la partition HOME : ", u8"Taille du système de fichiers HOME : ",
        u8"HOME utilisé : ", u8"HOME libre : ", u8"HOME n'est pas monté actuellement.",
        u8"Espace inutilisé sur la carte : ", u8"Dernière tentative : ",
        u8"Redimensionner la partition HOME", u8"Actualiser",
        u8"Impossible de lire la table de partitions depuis sysfs.",
        u8"Impossible de créer le fichier indicateur : ",
        u8"Impossible de supprimer le fichier indicateur : ",
        u8"Fichier indicateur introuvable (il a peut-être déjà été supprimé).",
        u8"Échec du redémarrage. L'app a-t-elle la permission pour 'doas reboot' ?"
    },
    {
        "pt",
        u8"Utilitário de Redimensionamento do HOME",
        u8"Algo deu errado", u8"OK",
        u8"Reiniciando...", u8"Aguarde enquanto o dispositivo reinicia.",
        u8"Tem certeza?",
        u8"Você ganhará %s após redimensionar. Isso faz backup dos seus arquivos, expande a partição para preencher o cartão, reformata e restaura seus arquivos. O dispositivo será reiniciado para fazer isso.",
        u8"Aviso: não há espaço não utilizado restante para recuperar.",
        u8"Você provavelmente não precisa fazer isso, mas é seguro executar mesmo assim.",
        u8"Voltar", u8"Fazer isso",
        u8"Um redimensionamento já está agendado para a próxima inicialização.",
        u8"Reinicie o dispositivo para aplicá-lo. Se você não solicitou isso, pode cancelar a solicitação abaixo.",
        u8"Fechar", u8"Cancelar Solicitação",
        u8"Este utilitário redimensiona a partição HOME para preencher o espaço restante no cartão microSD.",
        u8"Tamanho total do cartão microSD: ", u8"Tamanho da partição HOME: ", u8"Tamanho do sistema de arquivos HOME: ",
        u8"HOME usado: ", u8"HOME livre: ", u8"HOME não está montado no momento.",
        u8"Espaço não usado no cartão: ", u8"Última tentativa de redimensionar: ",
        u8"Redimensionar Partição HOME", u8"Atualizar",
        u8"Não foi possível ler as informações da tabela de partições no sysfs.",
        u8"Não foi possível criar o arquivo de solicitação: ",
        u8"Não foi possível remover o arquivo de solicitação: ",
        u8"O arquivo de solicitação não foi encontrado (pode já ter sido removido).",
        u8"Falha ao reiniciar. Este aplicativo tem permissão para executar 'doas reboot'?"
    },
    {
        "ru",
        u8"Утилита изменения раздела HOME",
        u8"Что-то пошло не так", u8"ОК",
        u8"Перезагрузка...", u8"Пожалуйста, подождите, устройство перезагружается.",
        u8"Вы уверены?",
        u8"После изменения размера вы получите %s. Файлы будут сохранены, раздел расширен на всю карту, отформатирован, а файлы восстановлены. Устройство перезагрузится.",
        u8"Внимание: неиспользуемого пространства больше нет.",
        u8"Вероятно, вам не нужно этого делать, но запуск безопасен.",
        u8"Назад", u8"Выполнить",
        u8"Изменение размера уже запланировано на следующую загрузку.",
        u8"Перезагрузите устройство для применения. Если вы не запрашивали это, отмените запрос ниже.",
        u8"Закрыть", u8"Отменить запрос",
        u8"Эта утилита расширяет раздел HOME на всё свободное место карты microSD.",
        u8"Общий размер карты microSD: ", u8"Размер раздела HOME: ", u8"Размер ФС HOME: ",
        u8"Занято в HOME: ", u8"Свободно в HOME: ", u8"HOME сейчас не смонтирован.",
        u8"Неиспользуемое место на карте: ", u8"Последняя попытка: ",
        u8"Расширить раздел HOME", u8"Обновить",
        u8"Не удалось прочитать таблицу разделов из sysfs.",
        u8"Не удалось создать файл запроса: ",
        u8"Не удалось удалить файл запроса: ",
        u8"Файл запроса не найден (возможно, уже удален).",
        u8"Не удалось перезагрузить. Есть ли права на 'doas reboot'?"
    },
    {
        "id",
        u8"Utilitas Ubah Ukuran Partisi HOME",
        u8"Terjadi kesalahan", u8"Oke",
        u8"Memulai ulang...", u8"Harap tunggu sementara perangkat dimulai ulang.",
        u8"Apakah Anda yakin?",
        u8"Anda akan mendapatkan %s setelah mengubah ukuran. Ini mencadangkan berkas Anda, memperluas partisi hingga memenuhi kartu, memformat ulang, dan memulihkan berkas Anda. Perangkat akan dimulai ulang.",
        u8"Perhatian: tidak ada ruang kosong yang tersisa untuk diklaim.",
        u8"Anda mungkin tidak perlu melakukan ini, namun tetap aman dijalankan.",
        u8"Kembali", u8"Lakukan.",
        u8"Pengubahan ukuran sudah dijadwalkan untuk boot berikutnya.",
        u8"Mulai ulang perangkat untuk menerapkannya. Jika tidak meminta ini, Anda dapat membatalkannya di bawah.",
        u8"Tutup", u8"Batalkan Permintaan",
        u8"Utilitas ini mengubah ukuran partisi HOME untuk mengisi ruang tersisa di kartu microSD Anda.",
        u8"Ukuran total kartu microSD: ", u8"Ukuran partisi HOME: ", u8"Ukuran sistem berkas HOME: ",
        u8"HOME terpakai: ", u8"HOME bebas: ", u8"HOME saat ini tidak terpasang.",
        u8"Ruang tidak terpakai di kartu: ", u8"Percobaan terakhir: ",
        u8"Ubah Ukuran Partisi HOME", u8"Segarkan",
        u8"Tidak dapat membaca informasi tabel partisi dari sysfs.",
        u8"Tidak dapat membuat berkas penanda: ",
        u8"Tidak dapat menghapus berkas penanda: ",
        u8"Berkas penanda tidak ditemukan (mungkin sudah dihapus).",
        u8"Gagal memulai ulang. Apakah aplikasi ini memiliki izin 'doas reboot'?"
    },
    {
        "de",
        u8"HOME-Partition vergrößern",
        u8"Etwas ist schiefgelaufen", u8"Okay",
        u8"Neustart...", u8"Bitte warten, während das Gerät neu startet.",
        u8"Sind Sie sicher?",
        u8"Sie gewinnen %s nach dem Vergrößern. Dabei werden Ihre Dateien gesichert, die Partition erweitert, neu formatiert und die Dateien wiederhergestellt. Das Gerät startet dazu neu.",
        u8"Hinweis: Es gibt keinen ungenutzten Speicherplatz mehr.",
        u8"Sie müssen dies wahrscheinlich nicht tun, es ist aber trotzdem sicher.",
        u8"Zurück", u8"Ausführen",
        u8"Eine Größenänderung ist bereits für den nächsten Start geplant.",
        u8"Starten Sie das Gerät neu, um sie anzuwenden. Falls nicht gewünscht, können Sie sie unten abbrechen.",
        u8"Schließen", u8"Anfrage abbrechen",
        u8"Dieses Werkzeug vergrößert die HOME-Partition auf den verbleibenden Platz der microSD-Karte.",
        u8"microSD-Gesamtgröße: ", u8"HOME-Partitionsgröße: ", u8"HOME-Dateisystemgröße: ",
        u8"HOME belegt: ", u8"HOME frei: ", u8"HOME ist derzeit nicht eingehängt.",
        u8"Ungenutzter Platz auf Karte: ", u8"Letzter Versuch: ",
        u8"HOME-Partition vergrößern", u8"Aktualisieren",
        u8"Partitionstabelle konnte nicht aus sysfs gelesen werden.",
        u8"Anfrage-Datei konnte nicht erstellt werden: ",
        u8"Anfrage-Datei konnte nicht entfernt werden: ",
        u8"Anfrage-Datei nicht gefunden (möglicherweise bereits entfernt).",
        u8"Neustart fehlgeschlagen. Hat diese App Berechtigung für 'doas reboot'?"
    },
    {
        "ja",
        u8"HOME パーティション拡張ツール",
        u8"エラーが発生しました", u8"OK",
        u8"再起動中...", u8"デバイスが再起動するまでお待ちください。",
        u8"よろしいですか？",
        u8"サイズ変更後、%s 増加します。ファイルをバックアップし、パーティションをカード全体に拡張・再フォーマットしてファイルを復元します。実行のためデバイスは再起動します。",
        u8"注意: 回収できる未使用領域がありません。",
        u8"おそらく実行する必要はありませんが、実行しても安全です。",
        u8"戻る", u8"実行する",
        u8"次回の起動時にサイズ変更が既に予定されています。",
        u8"適用するにはデバイスを再起動してください。心当たりがない場合は下からキャンセルできます。",
        u8"閉じる", u8"リクエストをキャンセル",
        u8"このユーティリティは、microSD カードの残りの空き容量に合わせて HOME パーティションを拡張します。",
        u8"microSD カード総容量: ", u8"HOME パーティション: ", u8"HOME ファイルシステム: ",
        u8"HOME 使用済み: ", u8"HOME 空き容量: ", u8"HOME は現在マウントされていません。",
        u8"カードの未使用領域: ", u8"前回の結果: ",
        u8"HOME パーティションを拡張", u8"更新",
        u8"sysfs からパーティションテーブル情報を読み取れませんでした。",
        u8"フラグファイルを作成できませんでした: ",
        u8"リクエストフラグを削除できませんでした: ",
        u8"リクエストフラグが見つかりませんでした（既に削除された可能性があります）。",
        u8"再起動に失敗しました。'doas reboot' の実行権限がありますか？"
    },
    {
        "sw",
        u8"Zana ya Kupanua Sehemu ya HOME",
        u8"Kuna tatizo limetokea", u8"Sawa",
        u8"Inawasha upya...", u8"Tafadhali subiri kifaa kikiwashwa upya.",
        u8"Una uhakika?",
        u8"Utapata %s baada ya kupanua. Hii inahifadhi nakala ya faili zako, kupanua sehemu kujaza kadi, kuifomati upya, na kurejesha faili zako. Kifaa kitawashwa upya.",
        u8"Tahadhari: hakuna nafasi isiyotumika iliyobaki.",
        u8"Huenda huhitaji kufanya hivi, lakini ni salama kuendesha.",
        u8"Rudi", u8"Fanya.",
        u8"Upanuzi tayari umepangwa kwa kuwasha kunakofuata.",
        u8"Washa upya kifaa ili kutekeleza. Kama hukuomba hili, unaweza kughairi hapa chini.",
        u8"Funga", u8"Ghairi Ombi",
        u8"Zana hii inapanua sehemu ya HOME ili kujaza nafasi iliyobaki kwenye kadi yako ya microSD.",
        u8"Ukubwa jumla wa kadi ya microSD: ", u8"Ukubwa wa sehemu ya HOME: ", u8"Ukubwa wa mfumo wa faili HOME: ",
        u8"HOME iliyotumika: ", u8"HOME iliyo wazi: ", u8"HOME haijapachikwa kwa sasa.",
        u8"Nafasi isiyotumika kwenye kadi: ", u8"Jaribio la mwisho: ",
        u8"Panua Sehemu ya HOME", u8"Onyesha Upya",
        u8"Imeshindwa kusoma jedwali la sehemu kutoka sysfs.",
        u8"Imeshindwa kuunda faili ya ombi: ",
        u8"Imeshindwa kuondoa faili ya ombi: ",
        u8"Faili ya ombi haikupatikana (huenda tayari imeondolewa).",
        u8"Imeshindwa kuwasha upya. Je, programu hii ina ruhusa ya 'doas reboot'?"
    }
}};

const ResizeStrings& get_resize_strings() {
    std::ifstream file(kLangFile);
    std::string code;
    if (file.is_open() && (file >> code)) {
        for (const auto& s : kResizeStrings) {
            if (code == s.code) return s;
        }
    }
    return kResizeStrings[2]; // "en"
}
constexpr const char* kRequestFlag = "/etc/player-flags/.home_resize_requested";
constexpr const char* kStatusFile = "/etc/player-flags/.home_resize_status";
constexpr const char* kDiskSizePath = "/sys/class/block/mmcblk0/size";
constexpr const char* kPartStartPath = "/sys/class/block/mmcblk0p2/start";
constexpr const char* kPartSizePath = "/sys/class/block/mmcblk0p2/size";
constexpr const char* kSectorSizePath = "/sys/block/mmcblk0/queue/hw_sector_size";

constexpr uint64_t kDefaultSectorSize = 512;

constexpr float kSidePadding = 24.0f;
constexpr float kButtonHeight = 55.0f;
constexpr float kRowSpacing = 16.0f;
constexpr float kBottomMargin = 20.0f;

std::optional<uint64_t> read_sysfs_u64(const std::string& path) {
    std::ifstream f(path);
    if (!f.good()) return std::nullopt;
    uint64_t value = 0;
    f >> value;
    if (f.fail()) return std::nullopt;
    return value;
}

bool path_exists(const std::string& path) {
    std::error_code ec;
    return fs::exists(path, ec) && !ec;
}

std::map<std::string, std::string> read_key_value_file(const std::string& path) {
    std::map<std::string, std::string> out;
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        out[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return out;
}

std::string human_size_kb(uint64_t kb) {
    char buf[64];
    double val = static_cast<double>(kb);
    const char* unit = "KB";
    if (val >= 1024.0 * 1024.0) {
        val /= 1024.0 * 1024.0;
        unit = "GB";
    } else if (val >= 1024.0) {
        val /= 1024.0;
        unit = "MB";
    }
    snprintf(buf, sizeof(buf), "%.2f %s", val, unit);
    return std::string(buf);
}

bool write_request_flag(std::string& err, const ResizeStrings& tr) {
    int fd = open(kRequestFlag, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) {
        err = std::string(tr.err_flag) + strerror(errno);
        return false;
    }

    close(fd);
    sync();
    return true;
}

struct DiskStats {
    bool valid = false;
    bool pending_reboot = false;
    std::string error;

    uint64_t disk_sectors = 0;
    uint64_t part_start = 0;
    uint64_t part_size_sectors = 0;
    uint64_t sector_size = kDefaultSectorSize;

    uint64_t part_size_kb = 0;
    uint64_t free_unallocated_kb = 0;

    bool fs_mounted = false;
    uint64_t fs_total_kb = 0;
    uint64_t fs_used_kb = 0;
    uint64_t fs_free_kb = 0;
};

DiskStats gather_stats(const ResizeStrings& tr) {
    DiskStats s;
    s.pending_reboot = path_exists(kRequestFlag);

    auto disk_sectors = read_sysfs_u64(kDiskSizePath);
    auto part_start = read_sysfs_u64(kPartStartPath);
    auto part_size = read_sysfs_u64(kPartSizePath);

    if (!disk_sectors || !part_start || !part_size) {
        s.error = tr.err_sysfs;
        return s;
    }

    s.disk_sectors = *disk_sectors;
    s.part_start = *part_start;
    s.part_size_sectors = *part_size;
    s.sector_size = read_sysfs_u64(kSectorSizePath).value_or(kDefaultSectorSize);

    uint64_t part_end = s.part_start + s.part_size_sectors - 1;
    uint64_t free_sectors = (s.disk_sectors > part_end + 1) ? (s.disk_sectors - part_end - 1) : 0;

    s.part_size_kb = s.part_size_sectors * s.sector_size / 1024;
    s.free_unallocated_kb = free_sectors * s.sector_size / 1024;

    struct statvfs vfs;
    if (statvfs(kMountPoint, &vfs) == 0) {
        s.fs_mounted = true;
        s.fs_total_kb = (static_cast<uint64_t>(vfs.f_blocks) * vfs.f_frsize) / 1024;
        uint64_t free_kb = (static_cast<uint64_t>(vfs.f_bfree) * vfs.f_frsize) / 1024;
        s.fs_free_kb = free_kb;
        s.fs_used_kb = (s.fs_total_kb > free_kb) ? (s.fs_total_kb - free_kb) : 0;
    }

    s.valid = true;
    return s;
}

float content_width() {
    return ImGui::GetWindowWidth() - kSidePadding * 2.0f;
}

// centers a single line of text
void center_text(const std::string& text) {
    float x = (ImGui::GetWindowWidth() - ImGui::CalcTextSize(text.c_str()).x) * 0.5f;
    ImGui::SetCursorPosX(x > kSidePadding ? x : kSidePadding);
    ImGui::TextUnformatted(text.c_str());
}

void center_text_colored(const ImVec4& color, const std::string& text) {
    float x = (ImGui::GetWindowWidth() - ImGui::CalcTextSize(text.c_str()).x) * 0.5f;
    ImGui::SetCursorPosX(x > kSidePadding ? x : kSidePadding);
    ImGui::TextColored(color, "%s", text.c_str());
}

// centers a multi-line wrapped string
void center_wrapped(const std::string& text, float width_fraction = 0.85f) {
    float width = ImGui::GetWindowWidth() * width_fraction;
    float x = (ImGui::GetWindowWidth() - width) * 0.5f;
    ImGui::SetCursorPosX(x);
    ImGui::PushTextWrapPos(x + width);
    ImGui::TextWrapped("%s", text.c_str());
    ImGui::PopTextWrapPos();
}

// A single button spanning the full width of the screen
bool full_width_button(const char* label, float height = kButtonHeight) {
    ImGui::SetCursorPosX(kSidePadding);
    return ImGui::Button(label, ImVec2(content_width(), height));
}

// Two buttons sharing a row, each filling half the content width.
void two_button_row(const char* left_label, const char* right_label, bool& left_clicked, bool& right_clicked, float height = kButtonHeight) {
    float button_width = (content_width() - kRowSpacing) / 2.0f;
    ImGui::SetCursorPosX(kSidePadding);
    left_clicked = ImGui::Button(left_label, ImVec2(button_width, height));
    ImGui::SameLine(0.0f, kRowSpacing);
    right_clicked = ImGui::Button(right_label, ImVec2(button_width, height));
}

void anchor_to_bottom(float area_height) {
    float y = ImGui::GetWindowHeight() - area_height - kBottomMargin;
    float min_y = ImGui::GetCursorPosY();
    ImGui::SetCursorPosY(y > min_y ? y : min_y);
}

}

enum class Page {
    MAIN,
    CONFIRM,
    PENDING_REBOOT,
    ERROR_PAGE,
    REBOOTING,
    EXIT,
};

struct AppState {
    const ResizeStrings& tr;
    DiskStats stats;
    std::map<std::string, std::string> last_status;
    Page current_page = Page::MAIN;
    std::string error_message;
    bool reboot_command_issued = false;

    explicit AppState(const ResizeStrings& strings) : tr(strings) {}

    void refresh() {
        stats = gather_stats(tr);
        last_status = path_exists(kStatusFile) ? read_key_value_file(kStatusFile) : std::map<std::string, std::string>{};
    }
};

Page render_error(AppState& state) {
    Page next = Page::ERROR_PAGE;

    center_text(state.tr.err_title);
    ImGui::Spacing();
    center_wrapped(state.error_message);

    anchor_to_bottom(kButtonHeight);
    if (full_width_button(state.tr.okay)) {
        state.refresh();
        next = Page::MAIN;
    }

    return next;
}

Page render_reboot(AppState& state) {
    ImGui::Spacing();
    ImGui::Spacing();
    center_text(state.tr.rebooting);
    center_wrapped(state.tr.reboot_wait);
    return Page::REBOOTING;
}

Page render_confirm(AppState& state) {
    Page next = Page::CONFIRM;

    center_text(state.tr.are_you_sure);
    ImGui::Spacing();
    char buf[512];
    snprintf(buf, sizeof(buf), state.tr.confirm_body_fmt, human_size_kb(state.stats.free_unallocated_kb).c_str());
    center_wrapped(buf);

    if (state.stats.free_unallocated_kb == 0) {
        ImGui::Spacing();
        center_text_colored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), state.tr.no_unused_head);
        center_wrapped(state.tr.no_unused_body);
    }

    anchor_to_bottom(kButtonHeight);
    bool back_clicked = false;
    bool confirm_clicked = false;
    two_button_row(state.tr.back, state.tr.do_it, back_clicked, confirm_clicked);

    if (back_clicked) {
        next = Page::MAIN;
    } else if (confirm_clicked) {
        std::string err;
        if (write_request_flag(err, state.tr)) {
            state.reboot_command_issued = false;
            next = Page::REBOOTING;
        } else {
            state.error_message = err;
            next = Page::ERROR_PAGE;
        }
    }

    return next;
}

Page render_pending_reboot(AppState& state) {
    Page next = Page::PENDING_REBOOT;

    center_text_colored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), state.tr.pending_head);
    ImGui::Spacing();
    center_wrapped(state.tr.pending_body);

    anchor_to_bottom(kButtonHeight);
    bool close_clicked = false;
    bool cancel_clicked = false;
    two_button_row(state.tr.close, state.tr.cancel_req, close_clicked, cancel_clicked);

    if (close_clicked) {
        next = Page::EXIT;
    } else if (cancel_clicked) {
        std::error_code ec;
        bool removed = fs::remove(kRequestFlag, ec);
        if (ec) {
            state.error_message = std::string(state.tr.err_remove_flag) + ec.message();
            next = Page::ERROR_PAGE;
        } else if (!removed) {
            state.error_message = state.tr.err_flag_missing;
            next = Page::ERROR_PAGE;
        } else {
            state.refresh();
            next = Page::MAIN;
        }
    }

    return next;
}

Page render_main(AppState& state) {
    Page next = Page::MAIN;
    const DiskStats& stats = state.stats;

    center_wrapped(state.tr.main_intro);
    ImGui::Spacing();

    if (!stats.valid) {
        center_text_colored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), stats.error);
    } else {
        center_text(std::string(state.tr.card_total) + human_size_kb(stats.disk_sectors * stats.sector_size / 1024));
        center_text(std::string(state.tr.home_part) + human_size_kb(stats.part_size_kb));

        if (stats.fs_mounted) {
            center_text(std::string(state.tr.home_fs) + human_size_kb(stats.fs_total_kb));
            center_text(std::string(state.tr.home_used) + human_size_kb(stats.fs_used_kb));
            center_text(std::string(state.tr.home_free) + human_size_kb(stats.fs_free_kb));
        } else {
            center_text_colored(ImVec4(1.0f, 0.8f, 0.2f, 1.0f), state.tr.home_not_mounted);
        }

        ImGui::Spacing();
        center_text(std::string(state.tr.unused_space) + human_size_kb(stats.free_unallocated_kb));
        ImGui::Spacing();
        ImGui::Separator();

        if (!state.last_status.empty()) {
            auto res_it = state.last_status.find("result");
            auto time_it = state.last_status.find("time");
            std::string res = res_it != state.last_status.end() ? res_it->second : "unknown";
            std::string time = time_it != state.last_status.end() ? time_it->second : "";
            ImVec4 color = (res == "success") ? ImVec4(0.4f, 0.9f, 0.4f, 1.0f) : ImVec4(1.0f, 0.4f, 0.4f, 1.0f);
            center_text_colored(color, std::string(state.tr.last_attempt) + res + " (" + time + ")");
            ImGui::Spacing();
        }
    }

    anchor_to_bottom(kButtonHeight * 2.0f + kRowSpacing);

    if (stats.valid && full_width_button(state.tr.btn_resize)) {
        next = Page::CONFIRM;
    }

    bool refresh_clicked = false;
    bool close_clicked = false;
    two_button_row(state.tr.btn_refresh, state.tr.close, refresh_clicked, close_clicked);

    if (refresh_clicked) {
        state.refresh();
    } else if (close_clicked) {
        next = Page::EXIT;
    }

    return next;
}

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        return -1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "Resize HOME",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        640,
        480,
        SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI);

    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC | SDL_RENDERER_ACCELERATED);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    {
        const char* baseFont = "/usr/share/fonts/NotoSans.ttf";
        const char* cjkFont  = "/usr/share/fonts/NotoSansSC.ttf";
        if (path_exists(baseFont)) {
            ImFontConfig baseCfg;
            io.Fonts->AddFontFromFileTTF(baseFont, 20.0f, &baseCfg);
            if (path_exists(cjkFont)) {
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

    ImVec4 accent(1.000f, 0.804f, 0.235f, 1.00f);
    {
        std::ifstream tf("/etc/player-flags/theme_color");
        std::string key;
        if (tf.is_open() && (tf >> key)) {
            if (key == "white")       accent = ImVec4(0.961f, 0.965f, 0.980f, 1.00f);
            else if (key == "purple") accent = ImVec4(0.702f, 0.533f, 1.000f, 1.00f);
            else if (key == "blue")   accent = ImVec4(0.302f, 0.651f, 1.000f, 1.00f);
            else if (key == "green")  accent = ImVec4(0.298f, 0.851f, 0.451f, 1.00f);
            else if (key == "red")    accent = ImVec4(1.000f, 0.361f, 0.424f, 1.00f);
        }
    }
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.FrameRounding = 6.0f;
    style.WindowPadding = ImVec2(20.0f, 16.0f);
    style.Colors[ImGuiCol_WindowBg]      = ImVec4(0.086f, 0.090f, 0.110f, 1.00f); // #16171C
    style.Colors[ImGuiCol_FrameBg]       = ImVec4(0.165f, 0.173f, 0.212f, 1.00f); // #2A2C36
    style.Colors[ImGuiCol_Button]        = ImVec4(0.165f, 0.173f, 0.212f, 1.00f);
    style.Colors[ImGuiCol_ButtonHovered] = ImVec4(accent.x * 0.34f, accent.y * 0.34f, accent.z * 0.34f, 1.00f);
    style.Colors[ImGuiCol_ButtonActive]  = ImVec4(accent.x, accent.y, accent.z, 0.90f);

    SDL_GameController* controller = nullptr;
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i)) {
            controller = SDL_GameControllerOpen(i);
            if (controller) break;
        }
    }

    const ResizeStrings& tr = get_resize_strings();
    AppState state(tr);
    state.refresh();
    if (state.stats.pending_reboot) {
        state.current_page = Page::PENDING_REBOOT;
    }

    bool running = true;
    while (running) {
        SDL_Event event;
        if (SDL_WaitEvent(&event)) {
            do {
                ImGui_ImplSDL2_ProcessEvent(&event);
                if (event.type == SDL_QUIT) running = false;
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
        ImGui::Begin("ResizeHome", nullptr, window_flags);

        center_text(state.tr.title);
        ImGui::Separator();
        ImGui::Spacing();

        switch (state.current_page) {
            case Page::MAIN:            state.current_page = render_main(state); break;
            case Page::CONFIRM:         state.current_page = render_confirm(state); break;
            case Page::PENDING_REBOOT:  state.current_page = render_pending_reboot(state); break;
            case Page::ERROR_PAGE:      state.current_page = render_error(state); break;
            case Page::REBOOTING:       state.current_page = render_reboot(state); break;
            case Page::EXIT:            running = false; break;
        }

        ImGui::End();

        ImGui::Render();
        SDL_SetRenderDrawColor(renderer, 22, 23, 28, 255);
        SDL_RenderClear(renderer);
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_RenderPresent(renderer);

        if (state.current_page == Page::REBOOTING && !state.reboot_command_issued) {
            state.reboot_command_issued = true;
            int rc = std::system("doas /sbin/reboot");
            if (rc != 0) {
                std::error_code ec;
                fs::remove(kRequestFlag, ec);
                state.error_message = state.tr.err_reboot;
                state.current_page = Page::ERROR_PAGE;
            }
        }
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
