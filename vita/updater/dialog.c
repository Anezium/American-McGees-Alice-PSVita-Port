#include "native.h"
#include "../compat.h"
#include "../gxm/device.h"
#include <psp2/appmgr.h>
#include <psp2/apputil.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/message_dialog.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void Sys_Print(const char *);
extern int UI_VitaUpdateMenu(void);
extern void GLimp_FrontEndSleep(void);
extern void Vita_DialogInput(int);
extern int FS_VitaPauseUI(void);
extern int FS_VitaResumeUI(int unmounted);

typedef struct {
    const char *lang, *question, *download, *install, *failed, *reopen, *recovery, *storage;
} Messages;
static const Messages languages[] = {
    {"INT", "Download from GitHub and restart Alice?", "Downloading and verifying…",
     "Installing… Keep Alice open.", "Update failed. The previous version was kept.",
     "Update installed. Reopen Alice from LiveArea.",
     "Reinstall the VPK with VitaShell. Keep updater_bak.", "Check free space on ux0:."},
    {"FRA", "Télécharger depuis GitHub et relancer Alice ?", "Téléchargement et vérification…",
     "Installation… Gardez Alice ouvert.", "Échec de la mise à jour. Version précédente conservée.",
     "Mise à jour installée. Relancez Alice depuis le LiveArea.",
     "Réinstallez le VPK avec VitaShell. Conservez updater_bak.", "Vérifiez l’espace libre sur ux0:."},
    {"DEU", "Von GitHub herunterladen und Alice neu starten?", "Download und Prüfung…",
     "Installation… Alice geöffnet lassen.", "Update fehlgeschlagen. Die vorige Version bleibt erhalten.",
     "Update installiert. Alice über LiveArea erneut starten.",
     "VPK mit VitaShell neu installieren. updater_bak behalten.", "Freien Speicher auf ux0: prüfen."},
    {"ESN", "¿Descargar desde GitHub y reiniciar Alice?", "Descargando y verificando…",
     "Instalando… No cierres Alice.", "Error de actualización. Se conservó la versión anterior.",
     "Actualización instalada. Vuelve a abrir Alice desde LiveArea.",
     "Reinstala el VPK con VitaShell. Conserva updater_bak.", "Comprueba el espacio libre en ux0:."}
};

static struct {
    Release release;
    SceUID thread;
    atomic_int done, percent;
    int available, result, unmounted, storage;
} task;

void up_progress(int value) { atomic_store(&task.percent, value); }

static int release_mount(void) {
    task.unmounted = sceAppMgrUmount("app0:") == 0;
    return task.unmounted;
}

static int flush(void) { return sceIoSync("ux0:", 0) >= 0; }

static int worker(SceSize size, void *arg) {
    (void)arg;
    if (!size) task.available = up_check(&task.release);
    else {
        const Install paths = {"ux0:app/ALICE1001", VITA_DATA_DIR "/updater_tmp",
            VITA_DATA_DIR "/updater_bak", up_fetch, release_mount, sceIoRename, flush, up_progress};
        uint64_t total, space;
        task.storage = sceAppMgrGetDevInfo("ux0:", &total, &space) < 0 || space < UP_MAX_TOTAL;
        if (!task.storage)
            task.result = up_install(&paths, &task.release, up_version(ALICE_VITA_APP_VER));
    }
    atomic_store(&task.done, 1);
    return 0;
}

static int start(int install) {
    atomic_store(&task.done, 0);
    task.thread = sceKernelCreateThread("AliceUpdate", worker, 0x10000110, 512*1024, 0, 0, NULL);
    if (task.thread < 0) return 0;
    if (sceKernelStartThread(task.thread, install ? sizeof install : 0, install ? &install : NULL) < 0) {
        sceKernelDeleteThread(task.thread);
        return 0;
    }
    return 1;
}

static void join(void) {
    sceKernelWaitThreadEnd(task.thread, NULL, NULL);
    sceKernelDeleteThread(task.thread);
    task.thread = -1;
}

static int open_dialog(const char *text, int question, int progress) {
    SceMsgDialogParam param;
    sceMsgDialogParamInit(&param);
    SceMsgDialogUserMessageParam msg = {0};
    SceMsgDialogProgressBarParam bar = {0};
    if (progress) {
        bar.barType = SCE_MSG_DIALOG_PROGRESSBAR_TYPE_PERCENTAGE;
        bar.msg = (const SceChar8 *)text;
        param.mode = SCE_MSG_DIALOG_MODE_PROGRESS_BAR;
        param.progBarParam = &bar;
    } else {
        msg.buttonType = question ? SCE_MSG_DIALOG_BUTTON_TYPE_YESNO : SCE_MSG_DIALOG_BUTTON_TYPE_OK;
        msg.msg = (const SceChar8 *)text;
        param.mode = SCE_MSG_DIALOG_MODE_USER_MSG;
        param.userMsgParam = &msg;
    }
    return sceMsgDialogInit(&param) == 0;
}

static int message(void *image, const char *text, int question) {
    if (!open_dialog(text, question, 0)) return 0;
    int ok = 1;
    while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) {
        if (gxm_dialog_present(image) < 0) {
            ok = 0;
            sceMsgDialogAbort();
            break;
        }
    }
    SceMsgDialogResult result = {0};
    int accepted = ok && sceMsgDialogGetResult(&result) == 0 &&
        result.result == SCE_COMMON_DIALOG_RESULT_OK && result.buttonId == SCE_MSG_DIALOG_BUTTON_ID_YES;
    sceMsgDialogTerm();
    return accepted;
}

static void progress_dialog(void *image, const Messages *m) {
    if (!open_dialog(m->download, 0, 1)) return;
    if (!start(1)) {
        sceMsgDialogAbort();
        sceMsgDialogTerm();
        return;
    }
    int writing = 0, closing = 0;
    while (sceMsgDialogGetStatus() == SCE_COMMON_DIALOG_STATUS_RUNNING) {
        sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
        int percent = atomic_load(&task.percent);
        if (!writing && percent >= 74) {
            sceMsgDialogProgressBarSetMsg(SCE_MSG_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT,
                                          (const SceChar8 *)m->install);
            writing = 1;
        }
        sceMsgDialogProgressBarSetValue(SCE_MSG_DIALOG_PROGRESSBAR_TARGET_BAR_DEFAULT, percent);
        if (!closing && atomic_load(&task.done)) {
            if (sceMsgDialogClose() < 0) {
                sceMsgDialogAbort();
                break;
            }
            closing = 1;
        }
        if (gxm_dialog_present(image) < 0) {
            sceMsgDialogAbort();
            break;
        }
    }
    sceMsgDialogTerm();
    join();
}

static void prompt(void *image, const Messages *m) {
    char text[SCE_MSG_DIALOG_USER_MSG_SIZE];
    const Release *r = &task.release;
    unsigned tenths = (r->bytes*10u + 524288u) >> 20;
    snprintf(text, sizeof text, "Alice  " ALICE_VITA_APP_VER " → %s  (%u.%u MiB)\n\n%s\n\n%s",
             r->tag, tenths/10, tenths%10, r->notes, m->question);
    if (!message(image, text, 1)) return;
    int paused = FS_VitaPauseUI();
    if (paused) progress_dialog(image, m);
    if (task.result == UP_OK || task.result == UP_CLEANUP) {
        if (task.result == UP_CLEANUP) Sys_Print("Updater: scratch cleanup incomplete\n");
        sceAppMgrLoadExec("app0:/eboot.bin", NULL, NULL);
        message(image, m->reopen, 0);
        sceKernelExitProcess(0);
    } else if (task.result == UP_RECOVER || (paused && !FS_VitaResumeUI(task.unmounted))) {
        message(image, m->recovery, 0);
        sceKernelExitProcess(1);
    } else message(image, task.storage ? m->storage : m->failed, 0);
}

int Vita_UpdateStart(void) {
    int started = start(0);
    if (!started) Sys_Print("Updater: worker unavailable\n");
    return started;
}

// The engine only calls this between Com_Frame calls until the check is
// consumed. While the native dialog owns input, neither simulation nor the
// SMP renderer can write into the display ring.
int Vita_UpdatePoll(int enabled, const char *language) {
    if (!atomic_load(&task.done)) return 1;
    if (task.thread >= 0) join();
    if (!enabled || !task.available) return 0;
    if (!UI_VitaUpdateMenu()) return 1;
    const Messages *m = languages;
    for (unsigned i = 0; i < sizeof languages / sizeof *languages; ++i)
        if (!strcmp(language, languages[i].lang)) m = languages+i;
    void *image = malloc(AG_WIDTH*AG_HEIGHT*4);
    if (!image) return 0;
    GLimp_FrontEndSleep();
    if (gxm_dialog_capture(image) == 0) {
        SceAppUtilInitParam init = {0};
        SceAppUtilBootParam boot = {0};
        int owned = sceAppUtilInit(&init, &boot) == 0;
        Vita_DialogInput(1);
        prompt(image, m);
        gxm_dialog_finish();
        Vita_DialogInput(0);
        if (owned) sceAppUtilShutdown();
    }
    free(image);
    return 0;
}
