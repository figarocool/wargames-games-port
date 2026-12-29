#ifndef WARGAME_MEDIA_H
#define WARGAME_MEDIA_H

#include <SDL.h>
#include <SDL_mixer.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

enum { FOTOGRAMMI_PRONTI = 6 };

typedef struct {
    pid_t decoder_pid;
    int video_pipe;
    int audio_pipe;
    int failed;
    size_t frame_size;
    uint8_t *frame_pixels;   /* FOTOGRAMMI_PRONTI fotogrammi, usati a giro */
    SDL_Surface *fotogramma; /* allargato a 800x600, pronto da mostrare */
    SDL_AudioDeviceID audio_device;
    /* Due thread leggono da ffmpeg; "chiave" protegge i campi qui sotto. */
    SDL_Thread *legge_video, *legge_audio;
    SDL_mutex *chiave;
    SDL_cond *posto;         /* si e' liberato un posto fra i fotogrammi */
    int primo, pronti;
    int video_eof, audio_eof, basta;
    /* Tempo del filmato. */
    uint32_t next_frame_at;
    int saltati, partito;
    uint32_t fermato_a;
} MediaPlayer;

typedef struct {
    Mix_Music *voice;
    Mix_Music *phone_ring;
    Mix_Chunk *effects[19];
    unsigned key_counter;
    int ready;
    int lang;
} GameAudio;

/* Open decoders and the SDL audio output. Audio is optional at runtime. */
const char *media_asset_prefix(void);
int media_audio_init(GameAudio *audio);
void media_audio_close(GameAudio *audio);
void media_set_language(GameAudio *audio, int lang);
void media_voice(GameAudio *audio, const char *asset_name);
void media_stop_voice(GameAudio *audio);
uint32_t media_voice_length(const char *asset_name); /* in millesimi */
int media_voice_active(const GameAudio *audio);
void media_type_key(GameAudio *audio);
void media_typewriter_start(GameAudio *audio);
void media_enter_key(GameAudio *audio);
void media_dial(GameAudio *audio, int connected);
void media_sound(GameAudio *audio, const char *asset_name);
int media_sound_start(GameAudio *audio, const char *asset_name);
int media_sound_loop_start(GameAudio *audio, const char *asset_name);
void media_sound_stop(GameAudio *audio, int channel);
void media_phone_ring(GameAudio *audio);
/* Ferma o fa ripartire tutto l'audio (domanda di uscita). */
void media_pause_all(GameAudio *audio, int fermo);

/* Start a bundled MPEG clip; frames and sound are decoded by the ffmpeg CLI. */
int media_video_start(MediaPlayer *player, SDL_Window *finestra, const char *asset_name);
/* Poll both decoder pipes. Returns nonzero when playback has ended or failed. */
int media_video_update(MediaPlayer *player);
void media_video_pause(MediaPlayer *player, int fermo);
/* 800x600 ARGB8888, o NULL se il filmato lo mostra Windows da solo. */
const void *media_video_frame(const MediaPlayer *player);
void media_video_stop(MediaPlayer *player);
int media_video_active(const MediaPlayer *player);

#endif
