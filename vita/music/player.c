// SPDX-License-Identifier: GPL-2.0-only
#include <psp2/kernel/threadmgr.h>
#include "snd_local.h"
#include "snd_public.h"
#include "decode.h"
#include "player.h"

extern void Music_Update(void);
extern void MUSIC_StopAllSongs(void);

enum { MOVIE = MAX_MUSIC_SONGS, MAX_FRAMES = 512 };
typedef struct {
    byte *data;
    int bytes;
    MusicDecoder decoder;
} Track;
typedef struct {
    int song;
    float level, target;
    int ramp;
} Voice;

// Compressed files have a separate lifetime from the game's WAV cache.
// The engine thread opens them during registration. No filesystem call,
// allocation or engine callback runs on the PCM thread.
static Track tracks[MAX_MUSIC_SONGS + 1];
static Voice voices[2];
static SceUID gate = -1;
static int current = -1, movie, master, sfx_master;
static unsigned rendered[2], peaks[2];

static float unit_gain(float volume) {
    return !(volume > 0) ? 0 : volume > 1 ? 1 : volume;
}

static void update_sfx_master(void) {
    float gain = s_volume ? unit_gain(s_volume->value) : 1.0f;
    __atomic_store_n(&sfx_master, (int)(gain * 32768), __ATOMIC_RELAXED);
}

static void acquire(void) { sceKernelLockMutex(gate, 1, NULL); }
static void release(void) { sceKernelUnlockMutex(gate, 1); }

void VitaMusic_Init(void) {
    gate = sceKernelCreateMutex("AliceMusic", 0, 0, NULL);
    if (gate < 0) Sys_Print("VITA: music unavailable\n");
    current = music_currentsong = -1;
    voices[0].song = voices[1].song = -1;
    movie = 0;
    master = 32768;
    update_sfx_master();
    memset(rendered, 0, sizeof(rendered));
    memset(peaks, 0, sizeof(peaks));
}

static void free_track(Track *t) {
    free(t->data);
    t->data = NULL;
    t->bytes = 0;
}

static int load_track(Track *t, const char *path) {
    fileHandle_t file = 0;
    int n = FS_FOpenFileRead(path, &file, qtrue, qtrue);
    if (!file) return 0;
    byte *p = n > 0 && n <= (16 << 20) ? malloc(n) : NULL;
    int ok = p && FS_Read(p, n, file) == n;
    FS_FCloseFile(file);
    if (!ok) {
        free(p);
        return 0;
    }
    t->data = p;
    t->bytes = n;
    return 1;
}

void VitaMusic_Register(int index, const char *path) {
    if (gate < 0 || (unsigned)index >= MAX_MUSIC_SONGS || tracks[index].data) return;
    if (!load_track(&tracks[index], path)) Com_Printf("VITA: missing music %s\n", path);
    else Com_DPrintf("VITA: registered %s (%d bytes)\n", path, tracks[index].bytes);
}

void VitaMusic_FreeSongs(void) {
    // Called after stopping both channels. A movie owns a separate slot.
    if (gate >= 0) MUSIC_StopAllSongs();
    for (int i = 0; i < MAX_MUSIC_SONGS; ++i) free_track(&tracks[i]);
}

void S_MILES_ReleaseMP3Memory(void) {
    if (gate >= 0) {
        int playing = movie;
        acquire();
        movie = 0;
        release();
        if (playing) VitaMusic_Report();
    }
    free_track(&tracks[MOVIE]);
}

qboolean S_MILES_Preload_MP3File(const char *name) {
    if (gate < 0) return qfalse;
    S_MILES_ReleaseMP3Memory();
    return load_track(&tracks[MOVIE], name) ? qtrue : qfalse;
}

qboolean S_MILES_Play_LoadedMP3(int loop) {
    Track *t = &tracks[MOVIE];
    if (gate < 0 || !t->data) return qfalse;
    update_sfx_master();
    acquire();
    music_begin(&t->decoder, t->data, t->bytes, loop);
    movie = 1;
    release();
    Sys_Print("VITA: cinematic audio started\n");
    return qtrue;
}

int MUSIC_CurrentSongChannel(void) { return current; }

static void stop_voice(int i) {
    Voice *v = &voices[i];
    if (v->song >= 0 && (music_songs[v->song].flags & SONG_RESTART))
        tracks[v->song].decoder.primed = 0;
    v->song = -1;
    if (i == current) current = -1;
}

void MUSIC_StopChannel(int i) {
    if (gate < 0 || (unsigned)i >= 2) return;
    acquire();
    stop_voice(i);
    release();
}

void MUSIC_UpdateMusicVolumes(void) {
    float gain = unit_gain(s_musicVolume->value * music_volume);
    __atomic_store_n(&master, (int)(gain * 32768), __ATOMIC_RELAXED);
    music_volume_changed = 0;
}

qboolean MUSIC_PlaySong(const char *name) {
    int song = MUSIC_FindSong(name);
    if (gate < 0 || (unsigned)song >= MAX_MUSIC_SONGS || !tracks[song].data) return qfalse;
    if (current >= 0 && music_currentsong == song) return qtrue;
    music_song_t *s = &music_songs[song];
    Track *t = &tracks[song];
    MUSIC_UpdateMusicVolumes();
    acquire();
    int next = current < 0 ? 0 : 1 - current;
    int fade = 0;
    if (current >= 0) {
        if (!(s->flags & SONG_INTERRUPT) && s->fadetime > 0 && s->fadetime <= 120)
            fade = (int)(48000 * s->fadetime);
        if (fade) {
            voices[current].target = 0;
            voices[current].ramp = fade;
        } else stop_voice(current);
    }
    stop_voice(next);
    // A non-restarting song keeps the exact MP3 reservoir, sample and phase
    // at which its previous voice stopped, without a seek from the beginning.
    if (!t->decoder.primed || t->decoder.ended || (s->flags & SONG_RESTART))
        music_begin(&t->decoder, t->data, t->bytes, s->flags & SONG_LOOP);
    float vol = unit_gain(s->volume);
    voices[next] = (Voice){song, fade ? 0 : vol, vol, fade};
    current = next;
    music_currentsong = song;
    release();
    Com_Printf("VITA: music started %s\n", s->path);
    return qtrue;
}

void MUSIC_CheckForStoppedSongs(void) {
    if (gate < 0 || current < 0 || sceKernelTryLockMutex(gate, 1) < 0) return;
    int done = voices[current].song < 0;
    if (done) current = music_currentsong = -1;
    release();
    if (done) MUSIC_SongEnded();
}

static void mix_voice(Voice *v, short *out, int frames, float volume) {
    int16_t block[MAX_FRAMES * 2];
    int kind = v->song == MOVIE;
    MusicDecoder *d = &tracks[v->song].decoder;
    if (v->ramp && v->target == 0 && v->ramp < frames) frames = v->ramp;
    int n = music_decode(d, block, frames);
    rendered[kind] += n;
    float step = v->ramp ? (v->target - v->level) / v->ramp : 0;
    for (int i = 0; i < n; ++i) {
        if (v->ramp) {
            v->level += step;
            if (!--v->ramp) v->level = v->target;
        }
        float amp = v->level * volume;
        for (int c = 2*i; c < 2*i + 2; ++c) {
            int sample = (int)(block[c] * amp);
            unsigned magnitude = abs(sample);
            if (magnitude > peaks[kind]) peaks[kind] = magnitude;
            sample += out[c];
            out[c] = sample < -32768 ? -32768 : sample > 32767 ? 32767 : sample;
        }
    }
    if (d->ended || (!v->ramp && !v->target)) v->song = -1;
}

void VitaMusic_Mix(short *out, int frames) {
    if (gate < 0 || (unsigned)frames > MAX_FRAMES) return;
    acquire();
    if (movie) {
        Voice video = {MOVIE, 1, 1, 0};
        mix_voice(&video, out, frames, __atomic_load_n(&sfx_master, __ATOMIC_RELAXED) / 32768.0f);
    } else {
        float volume = __atomic_load_n(&master, __ATOMIC_RELAXED) / 32768.0f;
        for (int i = 0; i < 2; ++i)
            if (voices[i].song >= 0) mix_voice(&voices[i], out, frames, volume);
    }
    release();
}

void VitaMusic_Update(void) {
    update_sfx_master();
    S_QUAKE_Update();
    if (gate >= 0 && !movie) Music_Update();
}

void VitaMusic_Stop(qboolean music) {
    S_QUAKE_StopAllSounds(music);
    if (music) MUSIC_FreeAllSongs();
}

void VitaMusic_Report(void) {
    if (gate < 0) return;
    acquire();
    unsigned music = rendered[0], video = rendered[1], mp = peaks[0], vp = peaks[1];
    release();
    Com_Printf("VITA: MP3 music_frames=%u peak=%u video_frames=%u peak=%u\n", music, mp, video, vp);
}

void VitaMusic_Shutdown(void) {
    if (gate < 0) return;
    VitaMusic_Report();
    VitaMusic_FreeSongs();
    S_MILES_ReleaseMP3Memory();
    sceKernelDeleteMutex(gate);
    gate = -1;
    music_loaded = music_active = 0;
    current_soundtrack[0] = 0;
}
