#include "video.h"

#include <raylib.h>
#include <math.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
typedef HMODULE BibliotecaDinamica;
#else
#include <dlfcn.h>
typedef void *BibliotecaDinamica;
#endif

#define LARGURA_VIDEO 1280
#define ALTURA_VIDEO 720

typedef struct libvlc_instance_t libvlc_instance_t;
typedef struct libvlc_media_t libvlc_media_t;
typedef struct libvlc_media_player_t libvlc_media_player_t;

typedef libvlc_instance_t *(*CriarInstancia)(int, const char *const *);
typedef void (*LiberarInstancia)(libvlc_instance_t *);
typedef libvlc_media_t *(*CriarMidia)(libvlc_instance_t *, const char *);
typedef void (*LiberarMidia)(libvlc_media_t *);
typedef libvlc_media_player_t *(*CriarPlayer)(libvlc_media_t *);
typedef void (*LiberarPlayer)(libvlc_media_player_t *);
typedef int (*ReproduzirPlayer)(libvlc_media_player_t *);
typedef void (*PararPlayer)(libvlc_media_player_t *);
typedef int (*ObterEstadoPlayer)(libvlc_media_player_t *);
typedef int64_t (*ObterTempoPlayer)(libvlc_media_player_t *);
typedef void (*DefinirTempoPlayer)(libvlc_media_player_t *, int64_t);
typedef void (*PausarPlayer)(libvlc_media_player_t *, int);
typedef int (*DefinirVolumePlayer)(libvlc_media_player_t *, int);
typedef void (*ConfigurarCallbacksVideo)(libvlc_media_player_t *,
                                         void *(*)(void *, void **),
                                         void (*)(void *, void *, void *const *),
                                         void (*)(void *, void *), void *);
typedef void (*ConfigurarFormatoVideo)(libvlc_media_player_t *, const char *,
                                       unsigned int, unsigned int, unsigned int);

typedef struct
{
    CriarInstancia criarInstancia;
    LiberarInstancia liberarInstancia;
    CriarMidia criarMidia;
    LiberarMidia liberarMidia;
    CriarPlayer criarPlayer;
    LiberarPlayer liberarPlayer;
    ReproduzirPlayer reproduzirPlayer;
    PararPlayer pararPlayer;
    ObterEstadoPlayer obterEstadoPlayer;
    ObterTempoPlayer obterTempoPlayer;
    DefinirTempoPlayer definirTempoPlayer;
    PausarPlayer pausarPlayer;
    DefinirVolumePlayer definirVolumePlayer;
    ConfigurarCallbacksVideo configurarCallbacksVideo;
    ConfigurarFormatoVideo configurarFormatoVideo;
} ApiLibVlc;

static BibliotecaDinamica bibliotecaVlc;
#ifdef _WIN32
static char diretorioVlc[260];
#endif
static ApiLibVlc apiVlc;
static libvlc_instance_t *instanciaVlc;
static libvlc_media_player_t *playerVlc;
static Texture2D texturaVideo;
static unsigned char *pixelsVideo;
static atomic_flag travaPixels = ATOMIC_FLAG_INIT;
static atomic_bool quadroPronto = false;

static void adquirirTravaPixels(void)
{
    while (atomic_flag_test_and_set_explicit(&travaPixels, memory_order_acquire)) {}
}

static void liberarTravaPixels(void)
{
    atomic_flag_clear_explicit(&travaPixels, memory_order_release);
}

static void *travarQuadro(void *contexto, void **planos)
{
    (void)contexto;
    adquirirTravaPixels();
    planos[0] = pixelsVideo;
    return pixelsVideo;
}

static void destravarQuadro(void *contexto, void *quadro, void *const *planos)
{
    (void)contexto;
    (void)quadro;
    (void)planos;
    atomic_store_explicit(&quadroPronto, true, memory_order_release);
    liberarTravaPixels();
}

static void apresentarQuadro(void *contexto, void *quadro)
{
    (void)contexto;
    (void)quadro;
}

static void converterQuadroParaRgba(void)
{
    size_t totalPixels = (size_t)LARGURA_VIDEO * ALTURA_VIDEO;
    for (size_t i = 0; i < totalPixels; i++)
    {
        unsigned char *pixel = &pixelsVideo[i * 4];
        unsigned char vermelho = pixel[0];
        pixel[0] = pixel[2];
        pixel[2] = vermelho;
        pixel[3] = 255;
    }
}

static bool carregarSimbolo(BibliotecaDinamica biblioteca, const char *nome,
                            void *destino, size_t tamanhoDestino)
{
#ifdef _WIN32
    FARPROC simbolo = GetProcAddress(biblioteca, nome);
#else
    void *simbolo = dlsym(biblioteca, nome);
#endif
    if (simbolo == NULL || tamanhoDestino != sizeof(simbolo)) return false;
    memcpy(destino, &simbolo, tamanhoDestino);
    return true;
}

static bool carregarBibliotecaVlc(void)
{
#ifdef _WIN32
    const char *diretorios[] = {
        "C:\\Program Files\\VideoLAN\\VLC\\",
        "C:\\Program Files (x86)\\VideoLAN\\VLC\\"
    };
    for (size_t i = 0; i < sizeof(diretorios) / sizeof(diretorios[0]); i++)
    {
        char caminhoDll[260];
        snprintf(caminhoDll, sizeof(caminhoDll), "%slibvlc.dll", diretorios[i]);
        SetDllDirectoryA(diretorios[i]);
        bibliotecaVlc = LoadLibraryA(caminhoDll);
        if (bibliotecaVlc != NULL)
        {
            snprintf(diretorioVlc, sizeof(diretorioVlc), "%s", diretorios[i]);
            break;
        }
    }
    if (bibliotecaVlc == NULL) bibliotecaVlc = LoadLibraryA("libvlc.dll");
#else
    bibliotecaVlc = dlopen("libvlc.so.5", RTLD_NOW | RTLD_LOCAL);
    if (bibliotecaVlc == NULL)
        bibliotecaVlc = dlopen("libvlc.so", RTLD_NOW | RTLD_LOCAL);
#endif
    if (bibliotecaVlc == NULL) return false;

#define CARREGAR_API(campo, nome) \
    if (!carregarSimbolo(bibliotecaVlc, nome, &apiVlc.campo, sizeof(apiVlc.campo))) return false
    CARREGAR_API(criarInstancia, "libvlc_new");
    CARREGAR_API(liberarInstancia, "libvlc_release");
    CARREGAR_API(criarMidia, "libvlc_media_new_path");
    CARREGAR_API(liberarMidia, "libvlc_media_release");
    CARREGAR_API(criarPlayer, "libvlc_media_player_new_from_media");
    CARREGAR_API(liberarPlayer, "libvlc_media_player_release");
    CARREGAR_API(reproduzirPlayer, "libvlc_media_player_play");
    CARREGAR_API(pararPlayer, "libvlc_media_player_stop");
    CARREGAR_API(obterEstadoPlayer, "libvlc_media_player_get_state");
    CARREGAR_API(obterTempoPlayer, "libvlc_media_player_get_time");
    CARREGAR_API(definirTempoPlayer, "libvlc_media_player_set_time");
    CARREGAR_API(pausarPlayer, "libvlc_media_player_set_pause");
    CARREGAR_API(definirVolumePlayer, "libvlc_audio_set_volume");
    CARREGAR_API(configurarCallbacksVideo, "libvlc_video_set_callbacks");
    CARREGAR_API(configurarFormatoVideo, "libvlc_video_set_format");
#undef CARREGAR_API
    return true;
}

static void liberarVideo(void)
{
    if (playerVlc != NULL)
    {
        apiVlc.pararPlayer(playerVlc);
        apiVlc.liberarPlayer(playerVlc);
        playerVlc = NULL;
    }
    if (instanciaVlc != NULL)
    {
        apiVlc.liberarInstancia(instanciaVlc);
        instanciaVlc = NULL;
    }
    if (IsTextureValid(texturaVideo))
    {
        UnloadTexture(texturaVideo);
        texturaVideo = (Texture2D){0};
    }
    free(pixelsVideo);
    pixelsVideo = NULL;
    if (bibliotecaVlc != NULL)
    {
#ifdef _WIN32
        FreeLibrary(bibliotecaVlc);
        SetDllDirectoryA(NULL);
#else
        dlclose(bibliotecaVlc);
#endif
        bibliotecaVlc = NULL;
    }
}

static bool inicializarVideo(const char *caminhoVideo)
{
    if (!carregarBibliotecaVlc())
    {
        TraceLog(LOG_ERROR, "LibVLC nao encontrada; a introducao nao pode ser reproduzida.");
        return false;
    }

#ifdef _WIN32
    char caminhoPlugins[320];
    snprintf(caminhoPlugins, sizeof(caminhoPlugins),
             "--plugin-path=%splugins", diretorioVlc);
    const char *argumentos[] = {"--no-video-title-show", "--quiet", caminhoPlugins};
    int quantidadeArgumentos = diretorioVlc[0] == '\0' ? 2 : 3;
#else
    const char *argumentos[] = {"--no-video-title-show", "--quiet"};
    int quantidadeArgumentos = 2;
#endif
    instanciaVlc = apiVlc.criarInstancia(quantidadeArgumentos, argumentos);
    if (instanciaVlc == NULL)
    {
        TraceLog(LOG_ERROR, "Nao foi possivel inicializar LibVLC.");
        return false;
    }

    const char *base = GetWorkingDirectory();
    if (base == NULL || base[0] == '\0') base = ".";
    char caminhoCompleto[1024];
    snprintf(caminhoCompleto, sizeof(caminhoCompleto), "%s/%s", base, caminhoVideo);
    libvlc_media_t *midia = apiVlc.criarMidia(instanciaVlc, caminhoCompleto);
    if (midia == NULL)
    {
        TraceLog(LOG_ERROR, "Nao foi possivel abrir o video de introducao: %s", caminhoCompleto);
        return false;
    }

    playerVlc = apiVlc.criarPlayer(midia);
    apiVlc.liberarMidia(midia);
    if (playerVlc == NULL)
    {
        TraceLog(LOG_ERROR, "Nao foi possivel criar o player da introducao.");
        return false;
    }

    pixelsVideo = calloc((size_t)LARGURA_VIDEO * ALTURA_VIDEO, 4);
    if (pixelsVideo == NULL)
    {
        TraceLog(LOG_ERROR, "Nao foi possivel alocar memoria para o video de introducao.");
        return false;
    }

    Image imagem = GenImageColor(LARGURA_VIDEO, ALTURA_VIDEO, BLACK);
    texturaVideo = LoadTextureFromImage(imagem);
    UnloadImage(imagem);
    if (!IsTextureValid(texturaVideo))
    {
        TraceLog(LOG_ERROR, "Nao foi possivel criar a textura do video de introducao.");
        return false;
    }

    apiVlc.configurarCallbacksVideo(playerVlc, travarQuadro, destravarQuadro,
                                    apresentarQuadro, NULL);
    apiVlc.configurarFormatoVideo(playerVlc, "RV32", LARGURA_VIDEO, ALTURA_VIDEO,
                                  LARGURA_VIDEO * 4);
    return true;
}

static bool prepararInicioAudio(void)
{
    apiVlc.definirVolumePlayer(playerVlc, 0);
    if (apiVlc.reproduzirPlayer(playerVlc) < 0)
    {
        TraceLog(LOG_ERROR, "Nao foi possivel iniciar o video de introducao.");
        return false;
    }

    double inicioPreparacao = GetTime();
    while (apiVlc.obterEstadoPlayer(playerVlc) != 3 ||
           apiVlc.obterTempoPlayer(playerVlc) < 450)
    {
        if (WindowShouldClose() || IsKeyPressed(KEY_ESCAPE)) return false;
        if (GetTime() - inicioPreparacao >= 5.0)
        {
            TraceLog(LOG_ERROR, "Tempo esgotado ao preparar o audio da introducao.");
            return false;
        }
        WaitTime(0.01);
    }

    apiVlc.pausarPlayer(playerVlc, 1);
    double inicioPausa = GetTime();
    while (apiVlc.obterEstadoPlayer(playerVlc) != 4)
    {
        if (WindowShouldClose() || IsKeyPressed(KEY_ESCAPE)) return false;
        if (GetTime() - inicioPausa >= 1.0)
        {
            TraceLog(LOG_ERROR, "Nao foi possivel pausar o video para reiniciar o audio.");
            return false;
        }
        WaitTime(0.01);
    }

    apiVlc.definirTempoPlayer(playerVlc, 0);
    WaitTime(0.05);
    apiVlc.definirVolumePlayer(playerVlc, 100);
    apiVlc.pausarPlayer(playerVlc, 0);
    return true;
}

void videoExecutarIntroducao(const char *caminhoVideo)
{
    if (!inicializarVideo(caminhoVideo) || !prepararInicioAudio())
    {
        liberarVideo();
        return;
    }

    while (!WindowShouldClose())
    {
        int estado = apiVlc.obterEstadoPlayer(playerVlc);
        if (estado == 6 || estado == 7 || estado == 5) break;
        if (IsKeyPressed(KEY_ESCAPE)) break;

        if (atomic_load_explicit(&quadroPronto, memory_order_acquire))
        {
            adquirirTravaPixels();
            if (atomic_exchange_explicit(&quadroPronto, false, memory_order_acq_rel))
            {
                converterQuadroParaRgba();
                UpdateTexture(texturaVideo, pixelsVideo);
            }
            liberarTravaPixels();
        }

        int largura = GetScreenWidth();
        int altura = GetScreenHeight();
        float escala = fminf((float)largura / LARGURA_VIDEO,
                            (float)altura / ALTURA_VIDEO);
        Rectangle destino = {
            (largura - LARGURA_VIDEO * escala) * 0.5f,
            (altura - ALTURA_VIDEO * escala) * 0.5f,
            LARGURA_VIDEO * escala,
            ALTURA_VIDEO * escala
        };

        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(texturaVideo,
                       (Rectangle){0.0f, 0.0f, (float)LARGURA_VIDEO, (float)ALTURA_VIDEO},
                       destino, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
        const char *instrucao = "ESC para pular";
        DrawText(instrucao, largura - MeasureText(instrucao, 18) - 24, altura - 38,
                 18, (Color){255, 255, 255, 180});
        EndDrawing();
    }

    liberarVideo();
}
