/* La finestra e il monitor a fosfori. L'effetto viene da Netshacker. */
#define _POSIX_C_SOURCE 200809L
#include "monitor.h"
#include "media.h"

#include <SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LARGHEZZA = 800, ALTEZZA = 600, FOTOGRAMMA = 16 };

static struct {
    SDL_Window *finestra;
    SDL_Renderer *disegno;   /* solo col display normale */
    SDL_Texture *foglio;
    SDL_GLContext gl;        /* solo con gli altri monitor */
    int tipo, effetto, intero, in_finestra;
    int x, y, larga, alta;   /* dove sta l'immagine dentro la finestra */
    uint32_t ultimo, costo;  /* ultimo disegno e quanto e' durato, in ms */
} m;

/* Vetro spento, fosforo acceso, fosforo al massimo. */
static const uint32_t COLORI[QUANTI_MONITOR][3] = {
    {0x000000, 0xffffff, 0xffffff},
    {0x000302, 0x12de72, 0x8dffc0},
    {0x0c0600, 0xffb52e, 0xffdfa6},
    {0x35297f, 0xb9b2ff, 0xe4e1ff},
    {0x000000, 0x56f27c, 0xffffff}
};

/* ---- OpenGL ------------------------------------------------------------- */

/* Le funzioni si chiedono tutte a SDL: il programma parte anche dove OpenGL
   non c'e'. */
#define GL_BASE(X) \
    X(void, BindTexture, (GLenum, GLuint)) \
    X(void, TexParameteri, (GLenum, GLenum, GLint)) \
    X(void, TexImage2D, (GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*)) \
    X(void, ClearColor, (GLfloat, GLfloat, GLfloat, GLfloat)) \
    X(void, Clear, (GLbitfield)) \
    X(void, GenTextures, (GLsizei, GLuint*)) \
    X(void, Viewport, (GLint, GLint, GLsizei, GLsizei)) \
    X(void, DrawArrays, (GLenum, GLint, GLsizei)) \
    X(void, TexSubImage2D, (GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void*))
#define X(r, name, args) static r (APIENTRY *b##name) args;
GL_BASE(X)
#undef X
#define GL_FUNCS(X) \
    X(PFNGLCREATESHADERPROC, CreateShader) X(PFNGLSHADERSOURCEPROC, ShaderSource) \
    X(PFNGLCOMPILESHADERPROC, CompileShader) X(PFNGLGETSHADERIVPROC, GetShaderiv) \
    X(PFNGLGETSHADERINFOLOGPROC, GetShaderInfoLog) X(PFNGLCREATEPROGRAMPROC, CreateProgram) \
    X(PFNGLATTACHSHADERPROC, AttachShader) X(PFNGLBINDATTRIBLOCATIONPROC, BindAttribLocation) \
    X(PFNGLLINKPROGRAMPROC, LinkProgram) X(PFNGLGETPROGRAMIVPROC, GetProgramiv) \
    X(PFNGLUSEPROGRAMPROC, UseProgram) X(PFNGLGETUNIFORMLOCATIONPROC, GetUniformLocation) \
    X(PFNGLUNIFORM1IPROC, Uniform1i) X(PFNGLUNIFORM1FPROC, Uniform1f) X(PFNGLUNIFORM2FPROC, Uniform2f) \
    X(PFNGLUNIFORM3FPROC, Uniform3f) X(PFNGLENABLEVERTEXATTRIBARRAYPROC, EnableVertexAttribArray) \
    X(PFNGLVERTEXATTRIBPOINTERPROC, VertexAttribPointer) X(PFNGLACTIVETEXTUREPROC, ActiveTexture_) \
    X(PFNGLGENFRAMEBUFFERSPROC, GenFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC, BindFramebuffer) \
    X(PFNGLFRAMEBUFFERTEXTURE2DPROC, FramebufferTexture2D) \
    X(PFNGLCHECKFRAMEBUFFERSTATUSPROC, CheckFramebufferStatus)
#define X(type, name) static type p##name;
GL_FUNCS(X)
#undef X


static const char VERTICI[] =
    "attribute vec2 p; varying vec2 uv; void main(){ uv = p*0.5+0.5; gl_Position = vec4(p,0.0,1.0); }";
/* Con i monitor a un colore solo conta quanto e' chiaro il punto. */
#define FOSFORI \
    "uniform sampler2D tex; uniform vec3 back, ink, peak; uniform float mono;\n" \
    "vec3 fosfori(vec2 p){ vec3 c = texture2D(tex,p).rgb; if (mono < 0.5) return c;\n" \
    " float l = max(dot(c,vec3(0.299,0.587,0.114)), max(c.r,max(c.g,c.b))*0.85);\n" \
    " return l < 0.75 ? mix(back,ink,l/0.75) : mix(ink,peak,(l-0.75)*4.0); }\n"
static const char PIATTO[] =
    FOSFORI "varying vec2 uv; void main(){ gl_FragColor = vec4(fosfori(vec2(uv.x,1.0-uv.y)),1.0); }";
static const char ALONE[] =
    FOSFORI "varying vec2 uv; uniform vec2 d; uniform float flip;\n"
    "vec3 leggi(vec2 p){ return flip > 0.5 ? fosfori(p) : texture2D(tex,p).rgb; }\n"
    "void main(){ vec2 q = vec2(uv.x, mix(uv.y, 1.0-uv.y, flip));\n"
    " vec3 c = leggi(q)*0.227;\n"
    " c += (leggi(q+d*1.38)+leggi(q-d*1.38))*0.316;\n"
    " c += (leggi(q+d*3.23)+leggi(q-d*3.23))*0.0705;\n"
    " gl_FragColor = vec4(c,1.0); }";
/* I fosfori si spengono piano: resta la parte piu' luminosa tra ora e prima */
static const char SCIA[] =
    FOSFORI "varying vec2 uv; uniform sampler2D old; uniform float fade;\n"
    "void main(){ vec3 now = fosfori(vec2(uv.x,1.0-uv.y));\n"
    " vec3 was = texture2D(old,uv).rgb*fade - 0.006;\n"
    " gl_FragColor = vec4(max(now,was),1.0); }";
static const char VETRO[] =
    FOSFORI "varying vec2 uv; uniform sampler2D glow; uniform sampler2D trail;\n"
    "uniform vec2 size; uniform float time, bend, power, line; uniform vec3 tint;\n"
    "float hash(vec2 v){ v = fract(v*vec2(0.1031,0.1137)); v += dot(v, v.yx+19.19); return fract((v.x+v.y)*v.x); }\n"
    "void main(){\n"
    " vec2 c = uv-0.5; vec2 q = uv + c*dot(c,c)*bend*2.0;\n"
    /* cornice: distanza dal bordo del vetro, ad angoli tondi */
    " vec2 px = (abs(q-0.5)-0.5)*size; float r = 0.035*size.x;\n"
    " vec2 e = max(px+r, 0.0); float out_ = length(e)-r + min(max(px.x+r,px.y+r),0.0);\n"
    " if (out_ > 0.0 && bend > 0.0) {\n"
    "  float edge = clamp(out_/(0.03*size.x),0.0,1.0);\n"
    "  vec3 near_ = texture2D(glow, clamp(vec2(q.x,q.y)-c*0.06,0.0,1.0)).rgb;\n"
    "  vec3 f = mix(vec3(0.015), vec3(0.085)+tint*0.035, edge) + near_*0.22*(1.0-edge);\n"
    "  gl_FragColor = vec4(f + (hash(gl_FragCoord.xy)-0.5)*0.012, 1.0); return; }\n"
    /* sincronismo imperfetto: qualche riga si sposta appena */
    " float wave = sin(q.y*9.0+time*1.7)*sin(q.y*23.0-time*2.9);\n"
    " float jerk = step(0.985, hash(vec2(floor(q.y*90.0), floor(time*12.0))));\n"
    " q.x += (wave*0.35 + jerk*(hash(vec2(floor(time*12.0),7.0))-0.5)*3.0)*power/size.x;\n"
    " vec2 t = vec2(q.x, 1.0-q.y);\n"
    " vec3 ink = fosfori(t);\n"
    " vec3 halo = texture2D(glow,q).rgb, tail = texture2D(trail,q).rgb;\n"
    " vec3 col = max(ink, back + (tail-back)*0.4*power);\n"
    " col += (halo-back)*(0.35+0.45*power);\n"
    /* righe del pennello elettronico, in fase con i caratteri */
    " float s = 0.5+0.5*cos(q.y*size.y/line*6.2832);\n"
    " col *= 1.0 - (0.10+0.14*power)*(1.0-s);\n"
    /* fascia luminosa che scende, disturbo, tremolio */
    " float band = fract(q.y + time*0.12); band = smoothstep(0.62,0.90,band)*(1.0-smoothstep(0.90,1.0,band));\n"
    " col += tint*band*0.045*power;\n"
    " float n = hash(gl_FragCoord.xy + floor(time*24.0)*vec2(37.0,17.0));\n"
    " float mid = 1.0-smoothstep(0.1,0.75,length(c));\n"
    " col += tint*(n*0.10+0.012)*mid*power;\n"
    " col *= 1.0 + (hash(vec2(floor(time*24.0),3.0))-0.5)*0.05*power;\n"
    " col *= 1.0 - dot(c,c)*0.42*power;\n"
    " gl_FragColor = vec4(col,1.0); }";

static GLuint prog_piatto, prog_alone, prog_scia, prog_vetro;
static GLuint immagine, fbo[4], tex[4]; /* 0-1 alone, 2-3 scia */
static int turno;

static GLuint pezzo(GLenum tipo, const char *testo) {
    GLuint id = pCreateShader(tipo);
    GLint ok = 0;
    pShaderSource(id, 1, &testo, NULL);
    pCompileShader(id);
    pGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (ok) return id;
    char errore[400] = "";
    pGetShaderInfoLog(id, sizeof(errore), NULL, errore);
    fprintf(stderr, "Monitor a fosfori non disponibile: %s\n", errore);
    return 0;
}

static GLuint programma(const char *testo) {
    GLuint v = pezzo(GL_VERTEX_SHADER, VERTICI), f = pezzo(GL_FRAGMENT_SHADER, testo), id;
    GLint ok = 0;
    if (!v || !f) return 0;
    id = pCreateProgram();
    pAttachShader(id, v);
    pAttachShader(id, f);
    pBindAttribLocation(id, 0, "p");
    pLinkProgram(id);
    pGetProgramiv(id, GL_LINK_STATUS, &ok);
    return ok ? id : 0;
}

static void prepara_immagine(GLuint id, int larga, int alta) {
    bBindTexture(GL_TEXTURE_2D, id);
    bTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    bTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    bTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    bTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    bTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, larga, alta, 0, GL_BGRA, GL_UNSIGNED_BYTE, NULL);
}

/* L'alone si calcola a un quarto della misura, la scia a meta'. */
static int ridotta(int intera, int i) { return intera / (i < 2 ? 4 : 2); }

static int accendi_opengl(void) {
    int manca = 0;
#define X(type, name) { char n[48]; snprintf(n, sizeof(n), "gl%s", #name); \
        if (n[strlen(n) - 1] == '_') n[strlen(n) - 1] = '\0'; \
        void *f = SDL_GL_GetProcAddress(n); memcpy(&p##name, &f, sizeof(f)); if (!f) manca = 1; }
    GL_FUNCS(X)
#undef X
#define X(r, name, args) { void *f = SDL_GL_GetProcAddress("gl" #name); memcpy(&b##name, &f, sizeof(f)); if (!f) manca = 1; }
    GL_BASE(X)
#undef X
    if (manca) return 0;
    prog_piatto = programma(PIATTO);
    prog_alone = programma(ALONE);
    prog_scia = programma(SCIA);
    prog_vetro = programma(VETRO);
    if (!prog_piatto || !prog_alone || !prog_scia || !prog_vetro) return 0;
    bGenTextures(1, &immagine);
    bGenTextures(4, tex);
    pGenFramebuffers(4, fbo);
    int ok = 1;
    for (int i = 0; i < 4; ++i) {
        prepara_immagine(tex[i], ridotta(LARGHEZZA, i), ridotta(ALTEZZA, i));
        pBindFramebuffer(GL_FRAMEBUFFER, fbo[i]);
        pFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex[i], 0);
        if (pCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) ok = 0;
        bClearColor(0, 0, 0, 1);
        bClear(GL_COLOR_BUFFER_BIT);
    }
    prepara_immagine(immagine, LARGHEZZA, ALTEZZA);
    return ok;
}

static GLint dove(GLuint p, const char *nome) { return pGetUniformLocation(p, nome); }

static void colore_a(GLint posto, uint32_t c) {
    pUniform3f(posto, (float)(c >> 16 & 255) / 255.f, (float)(c >> 8 & 255) / 255.f, (float)(c & 255) / 255.f);
}

static void usa(GLuint p, GLuint t0, GLuint t1, GLuint t2) {
    const GLuint t[3] = {t0, t1, t2};
    pUseProgram(p);
    for (int i = 2; i >= 0; --i) {
        pActiveTexture_((GLenum)(GL_TEXTURE0 + i));
        bBindTexture(GL_TEXTURE_2D, t[i]);
    }
    pUniform1i(dove(p, "tex"), 0);
    pUniform1f(dove(p, "mono"), m.tipo == MONITOR_NERO ? 0.f : 1.f);
    colore_a(dove(p, "back"), COLORI[m.tipo][0]);
    colore_a(dove(p, "ink"), COLORI[m.tipo][1]);
    colore_a(dove(p, "peak"), COLORI[m.tipo][2]);
}

static void disegna_su(int quale) {
    static const GLfloat quadro[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    pBindFramebuffer(GL_FRAMEBUFFER, quale < 0 ? 0 : fbo[quale]);
    if (quale < 0) bViewport(m.x, m.y, m.larga, m.alta);
    else bViewport(0, 0, ridotta(LARGHEZZA, quale), ridotta(ALTEZZA, quale));
    pEnableVertexAttribArray(0);
    pVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quadro);
    bDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}

/* L'immagine resta sempre in 4:3, al centro. */
static void misura(void) {
    int l, h;
    SDL_GL_GetDrawableSize(m.finestra, &l, &h);
    m.larga = l; m.alta = h;
    if (l * 3 > h * 4) m.larga = h * 4 / 3; else m.alta = l * 3 / 4;
    m.x = (l - m.larga) / 2;
    m.y = (h - m.alta) / 2;
}

static void mostra_fosfori(const void *punti) {
    int prima = 2 + turno, dopo = 3 - turno, pieno = m.effetto == EFFETTO_PIENO;
    uint32_t ora = SDL_GetTicks(), passati = ora - m.ultimo;
    misura();
    pActiveTexture_(GL_TEXTURE0);
    bBindTexture(GL_TEXTURE_2D, immagine);
    bTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, LARGHEZZA, ALTEZZA, GL_BGRA, GL_UNSIGNED_BYTE, punti);
    if (m.effetto == EFFETTO_SPENTO) {
        usa(prog_piatto, immagine, 0, 0);
    } else {
        usa(prog_alone, immagine, 0, 0);
        pUniform2f(dove(prog_alone, "d"), 4.f / LARGHEZZA, 0);
        pUniform1f(dove(prog_alone, "flip"), 1);
        disegna_su(0);
        usa(prog_alone, tex[0], 0, 0);
        pUniform2f(dove(prog_alone, "d"), 0, 4.f / ALTEZZA);
        pUniform1f(dove(prog_alone, "flip"), 0);
        disegna_su(1);
        turno = 1 - turno;
        usa(prog_scia, immagine, tex[prima], 0);
        pUniform1i(dove(prog_scia, "old"), 1);
        pUniform1f(dove(prog_scia, "fade"), (float)exp(-(double)passati / 110.0));
        disegna_su(dopo);
        usa(prog_vetro, immagine, tex[1], tex[dopo]);
        pUniform1i(dove(prog_vetro, "glow"), 1);
        pUniform1i(dove(prog_vetro, "trail"), 2);
        pUniform2f(dove(prog_vetro, "size"), (float)m.larga, (float)m.alta);
        pUniform1f(dove(prog_vetro, "time"), (float)(ora % 100000) / 1000.f);
        pUniform1f(dove(prog_vetro, "bend"), pieno ? 0.16f : 0.07f);
        pUniform1f(dove(prog_vetro, "power"), pieno ? 1.f : 0.35f);
        /* Una riga del pennello ogni due punti del gioco. */
        pUniform1f(dove(prog_vetro, "line"), (float)m.alta * 2.f / ALTEZZA);
        colore_a(dove(prog_vetro, "tint"), COLORI[m.tipo][1]);
    }
    pBindFramebuffer(GL_FRAMEBUFFER, 0);
    bClearColor(0, 0, 0, 1);
    bClear(GL_COLOR_BUFFER_BIT);
    disegna_su(-1);
    SDL_GL_SwapWindow(m.finestra);
}

/* ---- Finestra ----------------------------------------------------------- */

static void chiudi_finestra(void) {
    if (m.foglio) SDL_DestroyTexture(m.foglio);
    if (m.disegno) SDL_DestroyRenderer(m.disegno);
    if (m.gl) SDL_GL_DeleteContext(m.gl);
    if (m.finestra) SDL_DestroyWindow(m.finestra);
    m.foglio = NULL; m.disegno = NULL; m.gl = NULL; m.finestra = NULL;
}

/* Col display normale disegna SDL, senza scheda grafica: i colori restano
   esatti. Gli altri monitor vogliono una finestra OpenGL. */
static int apri_finestra(int con_opengl) {
    Uint32 modo = SDL_WINDOW_SHOWN | (con_opengl ? SDL_WINDOW_OPENGL : 0);
    modo |= m.intero ? SDL_WINDOW_FULLSCREEN_DESKTOP : m.in_finestra ? SDL_WINDOW_BORDERLESS : SDL_WINDOW_RESIZABLE;
    if (con_opengl) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    }
    m.finestra = SDL_CreateWindow("Wargames - C reconstruction", SDL_WINDOWPOS_CENTERED,
                                  SDL_WINDOWPOS_CENTERED, LARGHEZZA, ALTEZZA, modo);
    if (!m.finestra) return 0;
    if (con_opengl) {
        m.gl = SDL_GL_CreateContext(m.finestra);
        if (!m.gl || !accendi_opengl()) { chiudi_finestra(); return 0; }
        SDL_GL_SetSwapInterval(0); /* aspettare lo schermo rallenterebbe la storia */
    } else {
        m.disegno = SDL_CreateRenderer(m.finestra, -1, SDL_RENDERER_SOFTWARE);
        if (!m.disegno) m.disegno = SDL_CreateRenderer(m.finestra, -1, SDL_RENDERER_ACCELERATED);
        if (m.disegno) m.foglio = SDL_CreateTexture(m.disegno, SDL_PIXELFORMAT_ARGB8888,
                                                    SDL_TEXTUREACCESS_STREAMING, LARGHEZZA, ALTEZZA);
        if (!m.foglio) { chiudi_finestra(); return 0; }
        SDL_RenderSetLogicalSize(m.disegno, LARGHEZZA, ALTEZZA);
    }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_StartTextInput();
    return 1;
}

int monitor_scegli(int tipo, int effetto) {
    int serve = tipo != MONITOR_NORMALE, riuscito = 1;
    if (!m.finestra || serve != (m.gl != NULL)) {
        chiudi_finestra();
        if (!apri_finestra(serve)) {
            riuscito = 0;
            tipo = MONITOR_NORMALE;
            if (serve) apri_finestra(0);
        }
    }
    m.tipo = tipo;
    m.effetto = effetto;
    m.costo = 0;
    return riuscito && m.finestra;
}

static void percorso_scelte(char *dove_sta, size_t spazio) {
    snprintf(dove_sta, spazio, "%smonitor.cfg", media_asset_prefix());
}

void monitor_salva(void) {
    char percorso[256];
    percorso_scelte(percorso, sizeof(percorso));
    FILE *f = fopen(percorso, "w");
    if (!f) return;
    fprintf(f, "monitor=%d effetto=%d intero=%d\n", m.tipo, m.effetto, m.intero);
    fclose(f);
}

int monitor_apri(void) {
    char percorso[256];
    int tipo = MONITOR_NORMALE, effetto = EFFETTO_PIENO, intero = 1, a, b, c;
    percorso_scelte(percorso, sizeof(percorso));
    FILE *f = fopen(percorso, "r");
    if (f) {
        if (fscanf(f, "monitor=%d effetto=%d intero=%d", &a, &b, &c) == 3 && a >= 0 && a < QUANTI_MONITOR &&
            b >= 0 && b < QUANTI_EFFETTI) {
            tipo = a; effetto = b; intero = c != 0;
        }
        fclose(f);
    }
    /* Per le prove: finestra senza bordi, sempre 800x600. */
    m.in_finestra = getenv("WARGAME_WINDOWED") != NULL;
    m.intero = intero && !m.in_finestra;
    monitor_scegli(tipo, effetto);
    return m.finestra != NULL;
}

void monitor_chiudi(void) { chiudi_finestra(); }
SDL_Window *monitor_finestra(void) { return m.finestra; }
int monitor_tipo(void) { return m.tipo; }
int monitor_effetto(void) { return m.effetto; }
int monitor_schermo_intero(void) { return m.intero; }

void monitor_cambia_schermo_intero(void) {
    m.intero = !m.intero;
    SDL_SetWindowFullscreen(m.finestra, m.intero ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
}

int monitor_si_muove(void) {
    if (!m.gl || m.effetto == EFFETTO_SPENTO) return 0;
    /* Sui computer lenti si disegna meno spesso, per non rallentare il gioco. */
    uint32_t ogni = m.costo * 3 > FOTOGRAMMA ? m.costo * 3 : FOTOGRAMMA;
    return SDL_GetTicks() - m.ultimo >= ogni;
}

void monitor_mostra(const void *punti) {
    uint32_t inizio = SDL_GetTicks();
    if (m.gl) mostra_fosfori(punti);
    else if (m.disegno) {
        SDL_UpdateTexture(m.foglio, NULL, punti, LARGHEZZA * 4);
        SDL_SetRenderDrawColor(m.disegno, 0, 0, 0, 255);
        SDL_RenderClear(m.disegno);
        SDL_RenderCopy(m.disegno, m.foglio, NULL, NULL);
        SDL_RenderPresent(m.disegno);
    }
    m.ultimo = inizio;
    m.costo = SDL_GetTicks() - inizio;
}
