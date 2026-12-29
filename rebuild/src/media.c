#define _POSIX_C_SOURCE 200809L
#include "media.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#include <SDL_syswm.h>
#include <io.h>
#define F_OK 0
#define R_OK 4
#else
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>
#endif

enum { VIDEO_WIDTH = 800, VIDEO_HEIGHT = 592, VIDEO_RATE = 25, AUDIO_RATE = 48000 };

const char *media_asset_prefix(void) {
    if (access("Snd", F_OK) == 0) return "";
    if (access("../Snd", F_OK) == 0) return "../";
    return "";
}

static const char *const effect_names[19] = {
    "Waracdnd", "Warcords", "Wargrr", "Wargtr", "Warhtent", "Warlot1",
    "Warlstgm", "Warmiswn", "Warnocmp", "Warottt", "Warstwt", "Warswof2",
    "Warswoff", "Wartttsc", "Wartttts", "Wartxtsd", "Wartxtsdnew", "Warxor0", "Warxttt"
};

/* Resolve a sound effect filename without requiring installation or data extraction. */
static const char *sound_path(const char *name) {
    static char path[256];
    snprintf(path, sizeof(path), "%sSnd/%s.dat", media_asset_prefix(), name);
    return path;
}

/* Load one local PCM sound effect. */
static Mix_Chunk *load_effect(const char *name) {
    return Mix_LoadWAV(sound_path(name));
}

/* Initialize SDL_mixer and cache the supplied PCM effects and phone-ring MP3. */
int media_audio_init(GameAudio *audio) {
    memset(audio, 0, sizeof(*audio));
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return 0;
    Mix_Init(MIX_INIT_MP3);
    if (Mix_OpenAudio(44100, AUDIO_S16SYS, 2, 2048) != 0) return 0;
    for (size_t i = 0; i < sizeof(effect_names) / sizeof(effect_names[0]); i++)
        audio->effects[i] = load_effect(effect_names[i]);
    char ring_path[256];
    snprintf(ring_path, sizeof(ring_path), "%sSnd/Warphrng.dat", media_asset_prefix());
    SDL_RWops *ring_stream = SDL_RWFromFile(ring_path, "rb");
    if (ring_stream) audio->phone_ring = Mix_LoadMUSType_RW(ring_stream, MUS_MP3, 1);
    audio->ready = 1;
    return 1;
}

/* Stop and release the current WOPR voice/music stream. */
void media_stop_voice(GameAudio *audio) {
    if (!audio || !audio->ready) return;
    Mix_HaltMusic();
    if (audio->voice) Mix_FreeMusic(audio->voice);
    audio->voice = NULL;
}

/* Spoken terminal prompts finish before the next line is printed. */
int media_voice_active(const GameAudio *audio) {
    return audio && audio->ready && audio->voice && Mix_PlayingMusic();
}

/* Release all mixer resources before SDL shuts down. */
void media_audio_close(GameAudio *audio) {
    if (!audio) return;
    media_stop_voice(audio);
    if (audio->phone_ring) Mix_FreeMusic(audio->phone_ring);
    for (size_t i = 0; i < sizeof(audio->effects) / sizeof(audio->effects[0]); i++)
        if (audio->effects[i]) Mix_FreeChunk(audio->effects[i]);
    if (audio->ready) Mix_CloseAudio();
    Mix_Quit();
    memset(audio, 0, sizeof(*audio));
}

void media_set_language(GameAudio *audio, int lang) {
    if (audio) audio->lang = lang;
}

/* Le voci originali sono tutte MP3 a 128 kbit/s: 16 byte ogni millesimo. */
uint32_t media_voice_length(const char *asset_name) {
    char path[256];
    snprintf(path, sizeof(path), "%sWopr/%s.dat", media_asset_prefix(), asset_name);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    long byte = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : 0;
    fclose(f);
    return byte > 0 ? (uint32_t)byte / 16u : 0;
}

/* Play a named MP3 voice clip from the game's Wopr asset folder. */
void media_voice(GameAudio *audio, const char *asset_name) {
    if (!audio || !audio->ready || !asset_name) return;
    media_stop_voice(audio);
    char path[256];
    if (audio->lang == 1) {
        snprintf(path, sizeof(path), "%sWopr_it/%s.dat", media_asset_prefix(), asset_name);
        if (access(path, R_OK) != 0) {
            snprintf(path, sizeof(path), "%sWopr/%s.dat", media_asset_prefix(), asset_name);
        }
    } else {
        snprintf(path, sizeof(path), "%sWopr/%s.dat", media_asset_prefix(), asset_name);
    }
    SDL_RWops *stream = SDL_RWFromFile(path, "rb");
    if (!stream) return;
    audio->voice = Mix_LoadMUSType_RW(stream, MUS_MP3, 1);
    if (audio->voice) Mix_PlayMusic(audio->voice, 0);
}

/* Play the original typewriter sound on key input. */
void media_type_key(GameAudio *audio) {
    if (!audio || !audio->ready) return;
    media_sound(audio, (audio->key_counter++ & 1u) ? "Wartxtsdnew" : "Wartxtsd");
}

/* The original loads the automatic terminal-writing sample with looping on. */
void media_typewriter_start(GameAudio *audio) {
    (void)media_sound_loop_start(audio, "Wartxtsd");
}

/* Play the original return-key sound on command submission. */
void media_enter_key(GameAudio *audio) {
    media_sound(audio, "Warhtent");
}

/* Play a dial tone or a successful modem connection cue. */
void media_dial(GameAudio *audio, int connected) {
    if (!audio || !audio->ready) return;
    media_sound(audio, connected ? "Warnocmp" : "Warcords");
}

/* Play one cached effect by its original asset filename. */
void media_sound(GameAudio *audio, const char *asset_name) {
    (void)media_sound_start(audio, asset_name);
}

/* The original routes its PCM effects through FMOD channel zero. */
static int play_effect(GameAudio *audio, const char *asset_name, int loops) {
    if (!audio || !audio->ready || !asset_name) return -1;
    for (size_t i = 0; i < sizeof(effect_names) / sizeof(effect_names[0]); i++) {
        if (strcmp(effect_names[i], asset_name) == 0 && audio->effects[i]) {
            return Mix_PlayChannel(0, audio->effects[i], loops);
        }
    }
    return -1;
}

int media_sound_start(GameAudio *audio, const char *asset_name) {
    return play_effect(audio, asset_name, 0);
}

int media_sound_loop_start(GameAudio *audio, const char *asset_name) {
    return play_effect(audio, asset_name, -1);
}

void media_sound_stop(GameAudio *audio, int channel) {
    if (audio && audio->ready && channel >= 0) Mix_HaltChannel(channel);
}

/* Play the ring heard when David's modem receives a call. */
void media_phone_ring(GameAudio *audio) {
    if (!audio || !audio->ready || !audio->phone_ring) return;
    media_stop_voice(audio);
    Mix_PlayMusic(audio->phone_ring, 0);
}

void media_pause_all(GameAudio *audio, int fermo) {
    if (!audio || !audio->ready) return;
    if (fermo) { Mix_Pause(-1); Mix_PauseMusic(); }
    else { Mix_Resume(-1); Mix_ResumeMusic(); }
}

#ifdef _WIN32
/* Su Windows i filmati li mostra Windows stesso, come nell'originale, in un
   riquadro dentro la finestra del gioco. Se non ci riesce, si va avanti. */
static int comando_film(const char *testo) { return mciSendStringA(testo, NULL, 0, NULL) == 0; }

int media_video_start(MediaPlayer *player, SDL_Window *finestra, const char *asset_name) {
    char testo[600], corto[256];
    SDL_SysWMinfo info;
    int larga = VIDEO_WIDTH, alta = 600;
    memset(player, 0, sizeof(*player));
    player->video_pipe = player->audio_pipe = -1;
    SDL_VERSION(&info.version);
    if (!finestra || !SDL_GetWindowWMInfo(finestra, &info)) return 0;
    SDL_GetWindowSize(finestra, &larga, &alta);
    snprintf(testo, sizeof(testo), "%sVid\\%s.dat", media_asset_prefix(), asset_name);
    if (!GetFullPathNameA(testo, sizeof(corto), corto, NULL)) return 0;
    snprintf(testo, sizeof(testo), "open \"%s\" type mpegvideo alias film parent %llu style child",
             corto, (unsigned long long)(uintptr_t)info.info.win.window);
    if (!comando_film(testo)) return 0;
    player->decoder_pid = 1;
    /* Il gioco e' in 4:3: si tengono le stesse proporzioni a tutto schermo. */
    int l = larga, h = alta;
    if (larga * 3 > alta * 4) l = alta * 4 / 3; else h = larga * 3 / 4;
    snprintf(testo, sizeof(testo), "put film window at %d %d %d %d", (larga - l) / 2, (alta - h) / 2, l, h);
    if (comando_film(testo) && comando_film("play film")) return 1;
    media_video_stop(player);
    return 0;
}

int media_video_update(MediaPlayer *player) {
    char stato[32] = "";
    if (!player || player->decoder_pid <= 0) return 1;
    SDL_Delay(20);
    if (mciSendStringA("status film mode", stato, sizeof(stato), NULL) != 0) return 1;
    return strcmp(stato, "playing") != 0 && strcmp(stato, "paused") != 0;
}

void media_video_pause(MediaPlayer *player, int fermo) {
    if (!player || player->decoder_pid <= 0) return;
    comando_film(fermo ? "pause film" : "resume film");
    comando_film(fermo ? "window film state hide" : "window film state show");
}

const void *media_video_frame(const MediaPlayer *player) { (void)player; return NULL; }

void media_video_stop(MediaPlayer *player) {
    if (!player || player->decoder_pid <= 0) return;
    comando_film("close film");
    player->decoder_pid = -1;
}
#else
/* Close a file descriptor once and mark it as unavailable. */
static void close_fd(int *fd) {
    if (*fd >= 0) close(*fd);
    *fd = -1;
}

/* Close both FFmpeg output streams. */
static void close_child_pipes(MediaPlayer *player) {
    close_fd(&player->video_pipe);
    close_fd(&player->audio_pipe);
}

/* I tubi di Linux possono essere piccolissimi (8 KB, quando l'utente ne ha gia'
   molti aperti) e un fotogramma supera il milione di byte: letti fra un disegno e
   l'altro il filmato andrebbe al rallentatore. Due thread leggono di continuo. */
static ssize_t leggi_tubo(int fd, void *dove, size_t quanti) {
    ssize_t letti;
    do letti = read(fd, dove, quanti); while (letti < 0 && errno == EINTR);
    return letti;
}

static int thread_video(void *dati) {
    MediaPlayer *player = dati;
    for (;;) {
        SDL_LockMutex(player->chiave);
        while (player->pronti == FOTOGRAMMI_PRONTI && !player->basta) SDL_CondWait(player->posto, player->chiave);
        int basta = player->basta, libero = (player->primo + player->pronti) % FOTOGRAMMI_PRONTI;
        SDL_UnlockMutex(player->chiave);
        if (basta) break;
        uint8_t *dove = player->frame_pixels + (size_t)libero * player->frame_size;
        size_t usati = 0;
        while (usati < player->frame_size) {
            ssize_t letti = leggi_tubo(player->video_pipe, dove + usati, player->frame_size - usati);
            if (letti <= 0) break;
            usati += (size_t)letti;
        }
        if (usati < player->frame_size) break;
        SDL_LockMutex(player->chiave);
        ++player->pronti;
        SDL_UnlockMutex(player->chiave);
    }
    SDL_LockMutex(player->chiave);
    player->video_eof = 1;
    SDL_UnlockMutex(player->chiave);
    return 0;
}

/* Il suono si legge senza mai fermarsi, altrimenti ffmpeg fermerebbe anche le
   immagini. Non puo' accumularsene troppo: lo frenano gia' i fotogrammi. */
static int thread_audio(void *dati) {
    MediaPlayer *player = dati;
    uint8_t buffer[8192];
    size_t usati = 0;
    for (;;) {
        ssize_t letti = leggi_tubo(player->audio_pipe, buffer + usati, sizeof(buffer) - usati);
        if (letti <= 0) break;
        usati += (size_t)letti;
        size_t interi = usati & ~(size_t)3; /* due canali da 16 bit */
        if (player->audio_device) SDL_QueueAudio(player->audio_device, buffer, (uint32_t)interi);
        memmove(buffer, buffer + interi, usati - interi);
        usati -= interi;
    }
    SDL_LockMutex(player->chiave);
    player->audio_eof = 1;
    SDL_UnlockMutex(player->chiave);
    return 0;
}

/* Fork FFmpeg to decode a game MPEG into raw video frames and PCM audio. */
int media_video_start(MediaPlayer *player, SDL_Window *finestra, const char *asset_name) {
    (void)finestra;
    memset(player, 0, sizeof(*player));
    player->video_pipe = player->audio_pipe = -1;
    player->frame_size = (size_t)VIDEO_WIDTH * VIDEO_HEIGHT * 3;
    player->frame_pixels = malloc(player->frame_size * FOTOGRAMMI_PRONTI);
    player->chiave = SDL_CreateMutex();
    player->posto = SDL_CreateCond();
    player->fotogramma = SDL_CreateRGBSurfaceWithFormat(0, VIDEO_WIDTH, 600, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!player->frame_pixels || !player->chiave || !player->posto || !player->fotogramma) {
        player->failed = 1;
        media_video_stop(player);
        return 0;
    }

    char path[256];
    snprintf(path, sizeof(path), "%sVid/%s.dat", media_asset_prefix(), asset_name);
    int video_fds[2], audio_fds[2];
    if (pipe(video_fds) != 0) {
        player->failed = 1;
        media_video_stop(player);
        return 0;
    }
    if (pipe(audio_fds) != 0) {
        close(video_fds[0]); close(video_fds[1]);
        player->failed = 1;
        media_video_stop(player);
        return 0;
    }
    pid_t child = fork();
    if (child < 0) {
        close(video_fds[0]); close(video_fds[1]);
        close(audio_fds[0]); close(audio_fds[1]);
        player->failed = 1;
        media_video_stop(player);
        return 0;
    }
    if (child == 0) {
        dup2(video_fds[1], STDOUT_FILENO);
        dup2(audio_fds[1], 100);
        int null_device = open("/dev/null", O_WRONLY);
        if (null_device >= 0) dup2(null_device, STDERR_FILENO);
        int descriptors[] = {video_fds[0], video_fds[1], audio_fds[0], audio_fds[1], null_device};
        for (size_t i = 0; i < sizeof(descriptors) / sizeof(descriptors[0]); i++)
            if (descriptors[i] >= 0 && descriptors[i] != STDOUT_FILENO && descriptors[i] != STDERR_FILENO && descriptors[i] != 100)
                close(descriptors[i]);
        execlp("ffmpeg", "ffmpeg", "-nostdin", "-loglevel", "error", "-i", path,
               "-map", "0:v:0", "-an", "-f", "rawvideo", "-pix_fmt", "rgb24", "-fps_mode", "passthrough", "pipe:1",
               "-map", "0:a:0", "-vn", "-f", "s16le", "-acodec", "pcm_s16le", "-ar", "48000", "-ac", "2", "pipe:100",
               (char *)NULL);
        _exit(127);
    }
    close(video_fds[1]); close(audio_fds[1]);
    player->decoder_pid = child;
    player->video_pipe = video_fds[0];
    player->audio_pipe = audio_fds[0];
    SDL_AudioSpec wanted = {0}, obtained = {0};
    wanted.freq = AUDIO_RATE;
    wanted.format = AUDIO_S16SYS;
    wanted.channels = 2;
    wanted.samples = 2048;
    player->audio_device = SDL_OpenAudioDevice(NULL, 0, &wanted, &obtained, 0);
    if (player->audio_device && obtained.freq == AUDIO_RATE && obtained.channels == 2 && obtained.format == AUDIO_S16SYS)
        ; /* parte insieme al primo fotogramma */
    else if (player->audio_device) {
        SDL_CloseAudioDevice(player->audio_device);
        player->audio_device = 0;
    }
    player->next_frame_at = SDL_GetTicks();
    player->legge_video = SDL_CreateThread(thread_video, "video", player);
    player->legge_audio = SDL_CreateThread(thread_audio, "audio", player);
    if (!player->legge_video || !player->legge_audio) {
        player->failed = 1;
        media_video_stop(player);
        return 0;
    }
    return 1;
}

/* Prepara il fotogramma da mostrare, a 25 al secondo, e dice se e' finito. */
int media_video_update(MediaPlayer *player) {
    if (!player || player->failed || player->decoder_pid <= 0) return 1;
    int finito = 0;
    for (;;) {
        SDL_LockMutex(player->chiave);
        int pronti = player->pronti, primo = player->primo;
        finito = !pronti && player->video_eof && player->audio_eof;
        SDL_UnlockMutex(player->chiave);
        if (!pronti) break;
        /* Il tempo parte dal primo fotogramma, non da quando si lancia ffmpeg. */
        if (!player->partito) {
            player->partito = 1;
            player->next_frame_at = SDL_GetTicks();
            if (player->audio_device) SDL_PauseAudioDevice(player->audio_device, 0);
        }
        int32_t ritardo = (int32_t)(SDL_GetTicks() - player->next_frame_at);
        if (ritardo < 0) break;
        /* Se siamo indietro il fotogramma si salta, cosi' il filmato dura quanto
           deve e resta insieme al suono. Uno ogni tanto si mostra comunque. */
        int salta = ritardo > 80 && ++player->saltati < 5;
        if (!salta) {
            SDL_Surface *grezzo = SDL_CreateRGBSurfaceWithFormatFrom(
                player->frame_pixels + (size_t)primo * player->frame_size, VIDEO_WIDTH, VIDEO_HEIGHT, 24,
                VIDEO_WIDTH * 3, SDL_PIXELFORMAT_RGB24);
            /* L'originale allarga il filmato (800x592) a tutta la finestra. */
            if (grezzo) SDL_BlitScaled(grezzo, NULL, player->fotogramma, NULL);
            SDL_FreeSurface(grezzo);
            player->saltati = 0;
        }
        SDL_LockMutex(player->chiave);
        player->primo = (primo + 1) % FOTOGRAMMI_PRONTI;
        --player->pronti;
        SDL_CondSignal(player->posto);
        SDL_UnlockMutex(player->chiave);
        player->next_frame_at += 1000 / VIDEO_RATE;
        if (!salta) break;
    }
    if (finito && (int32_t)(SDL_GetTicks() - player->next_frame_at) >= 0 &&
        (!player->audio_device || SDL_GetQueuedAudioSize(player->audio_device) == 0)) {
        media_video_stop(player);
        return 1;
    }
    return 0;
}

void media_video_pause(MediaPlayer *player, int fermo) {
    if (player->audio_device && player->partito) SDL_PauseAudioDevice(player->audio_device, fermo);
    /* Il tempo passato in pausa non e' ritardo da recuperare. */
    if (fermo) player->fermato_a = SDL_GetTicks();
    else player->next_frame_at += SDL_GetTicks() - player->fermato_a;
}

const void *media_video_frame(const MediaPlayer *player) {
    return player->fotogramma ? player->fotogramma->pixels : NULL;
}

/* Stop FFmpeg and release its pipes, audio device, frame buffer, and texture. */
void media_video_stop(MediaPlayer *player) {
    if (!player) return;
    /* Si ferma ffmpeg di netto: i thread trovano il tubo chiuso ed escono. */
    if (player->chiave) {
        SDL_LockMutex(player->chiave);
        player->basta = 1;
        if (player->posto) SDL_CondSignal(player->posto);
        SDL_UnlockMutex(player->chiave);
    }
    if (player->decoder_pid > 0) {
        kill(player->decoder_pid, SIGKILL);
        waitpid(player->decoder_pid, NULL, 0);
    }
    player->decoder_pid = -1;
    if (player->legge_video) SDL_WaitThread(player->legge_video, NULL);
    if (player->legge_audio) SDL_WaitThread(player->legge_audio, NULL);
    player->legge_video = player->legge_audio = NULL;
    close_child_pipes(player);
    if (player->posto) SDL_DestroyCond(player->posto);
    if (player->chiave) SDL_DestroyMutex(player->chiave);
    player->posto = NULL;
    player->chiave = NULL;
    if (player->audio_device) {
        SDL_ClearQueuedAudio(player->audio_device);
        SDL_CloseAudioDevice(player->audio_device);
        player->audio_device = 0;
    }
    if (player->fotogramma) SDL_FreeSurface(player->fotogramma);
    free(player->frame_pixels);
    player->fotogramma = NULL;
    player->frame_pixels = NULL;
}
#endif

/* Return whether a decoder child is currently active. */
int media_video_active(const MediaPlayer *player) {
    return player && player->decoder_pid > 0;
}
