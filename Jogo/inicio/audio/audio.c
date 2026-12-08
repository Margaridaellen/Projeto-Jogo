#include "audio.h"

#include <math.h>
#include <stdio.h>
#include <stdbool.h>
#include <raylib.h>

static Music musicaMenu = {0};
static Music musicasJogo[2] = {0};
static Sound somClique = {0};
static Sound somDisparoDrone = {0};
static Sound somColetaPonto = {0};
static bool audioDisponivel = false;
static Music musicaAtual = {0};
static int indiceMusicaAtual = -1;
static int streamCorridaAtual = 0;
static bool transicaoMusicaCorrida = false;
static bool trechoCorridaEmLoop = false;
static bool transicaoEntraTrechoCorrida = false;
static bool transicaoVoltaInicioCorrida = false;
static float tempoTrechoCorrida = 0.0f;
static float tempoTransicaoCorrida = 0.0f;
static const float duracaoTransicaoCorrida = 0.10f;

static const char *resolverCaminhoAudio(const char *caminhoRelativo)
{
    static char caminho[1024];
    const char *base = GetWorkingDirectory();
    if (base == NULL || base[0] == '\0') base = ".";
    snprintf(caminho, sizeof(caminho), "%s/%s", base, caminhoRelativo);
    return caminho;
}

static Sound criarSomClique(void)
{
    const unsigned int taxaAmostragem = 22050;
    const unsigned int totalAmostras = taxaAmostragem / 8;
    short *amostras = MemAlloc(totalAmostras * sizeof(short));
    if (amostras == NULL) return (Sound){0};

    for (unsigned int i = 0; i < totalAmostras; i++)
    {
        float tempo = (float)i / (float)taxaAmostragem;
        float progresso = (float)i / (float)totalAmostras;
        float frequencia = 1050.0f - progresso * 420.0f;
        float envelope = (1.0f - progresso) * (1.0f - progresso);
        float tom = sinf(2.0f * PI * frequencia * tempo) * 0.72f +
                    sinf(2.0f * PI * frequencia * 2.0f * tempo) * 0.18f;
        amostras[i] = (short)(tom * envelope * 23000.0f);
    }

    Wave onda = {totalAmostras, taxaAmostragem, 16, 1, amostras};
    Sound clique = LoadSoundFromWave(onda);
    MemFree(amostras);
    return clique;
}

static Sound criarSomDisparoDrone(void)
{
    const unsigned int taxaAmostragem = 22050;
    const unsigned int totalAmostras = taxaAmostragem / 5;
    short *amostras = MemAlloc(totalAmostras * sizeof(short));
    if (amostras == NULL) return (Sound){0};

    for (unsigned int i = 0; i < totalAmostras; i++)
    {
        float tempo = (float)i / (float)taxaAmostragem;
        float progresso = (float)i / (float)totalAmostras;
        float frequencia = 920.0f - progresso * 650.0f;
        float fase = fmodf(frequencia * tempo, 1.0f);
        float ondaQuadrada = fase < 0.5f ? 1.0f : -1.0f;
        float ruido = sinf(tempo * 11831.0f) * sinf(tempo * 7349.0f);
        float envelope = expf(-progresso * 6.5f) * fminf(1.0f, progresso * 24.0f);
        float sinal = ondaQuadrada * 0.68f + ruido * 0.32f;
        amostras[i] = (short)(sinal * envelope * 19000.0f);
    }

    Wave onda = {totalAmostras, taxaAmostragem, 16, 1, amostras};
    Sound disparo = LoadSoundFromWave(onda);
    MemFree(amostras);
    return disparo;
}

static Sound criarSomColetaPonto(void)
{
    const unsigned int taxaAmostragem = 22050;
    const unsigned int totalAmostras = taxaAmostragem / 3;
    short *amostras = MemAlloc(totalAmostras * sizeof(short));
    if (amostras == NULL) return (Sound){0};

    const float frequencias[] = {784.0f, 987.8f, 1174.7f};
    const float inicios[] = {0.0f, 0.065f, 0.13f};
    for (unsigned int i = 0; i < totalAmostras; i++)
    {
        float tempo = (float)i / (float)taxaAmostragem;
        float sinal = 0.0f;

        for (int nota = 0; nota < 3; nota++)
        {
            float decorrido = tempo - inicios[nota];
            if (decorrido < 0.0f) continue;

            float ataque = fminf(1.0f, decorrido * 100.0f);
            float envelope = ataque * expf(-decorrido * 11.0f);
            float fase = 2.0f * PI * frequencias[nota] * decorrido;
            float sino = sinf(fase) + sinf(fase * 2.0f) * 0.18f +
                         sinf(fase * 3.0f) * 0.05f;
            sinal += sino * envelope * 0.38f;
        }

        float finalSuave = fminf(1.0f, (float)(totalAmostras - i) / 550.0f);
        amostras[i] = (short)(sinal * finalSuave * 17000.0f);
    }

    Wave dadosOnda = {totalAmostras, taxaAmostragem, 16, 1, amostras};
    Sound coleta = LoadSoundFromWave(dadosOnda);
    MemFree(amostras);
    return coleta;
}

void audioInicializar(void)
{
    InitAudioDevice();
    audioDisponivel = IsAudioDeviceReady();
    if (!audioDisponivel)
    {
        TraceLog(LOG_WARNING, "Audio indisponivel; o jogo sera iniciado sem musica.");
        return;
    }

    musicaMenu = LoadMusicStream(resolverCaminhoAudio(
        "musica Jogo/Sonic The Hedgehog OST - Green Hill Zone(MP3_160K).mp3"));
    musicasJogo[0] = LoadMusicStream(resolverCaminhoAudio(
        "musica Jogo/Super Sonic Racing(MP3_160K).mp3"));
    musicasJogo[1] = LoadMusicStream(resolverCaminhoAudio(
        "musica Jogo/Super Sonic Racing(MP3_160K).mp3"));
    somClique = criarSomClique();
    somDisparoDrone = criarSomDisparoDrone();
    somColetaPonto = criarSomColetaPonto();

    if (!IsMusicValid(musicaMenu))
        TraceLog(LOG_ERROR, "Nao foi possivel carregar a musica do menu.");
    if (!IsMusicValid(musicasJogo[0]) || !IsMusicValid(musicasJogo[1]))
        TraceLog(LOG_ERROR, "Nao foi possivel carregar a musica da corrida.");
    if (!IsSoundValid(somClique))
        TraceLog(LOG_WARNING, "Nao foi possivel carregar o som dos botoes.");
    if (!IsSoundValid(somDisparoDrone))
        TraceLog(LOG_WARNING, "Nao foi possivel carregar o som dos disparos.");
    if (!IsSoundValid(somColetaPonto))
        TraceLog(LOG_WARNING, "Nao foi possivel carregar o som da coleta de pontos.");
}

void audioAtualizarMusica(int indiceTrilha, float dt)
{
    if (!audioDisponivel) return;
    if (indiceMusicaAtual != indiceTrilha)
    {
        if (indiceMusicaAtual == 0 && IsMusicValid(musicaAtual))
            StopMusicStream(musicaAtual);
        else if (indiceMusicaAtual == 1)
        {
            for (int i = 0; i < 2; i++)
                if (IsMusicValid(musicasJogo[i])) StopMusicStream(musicasJogo[i]);
        }

        indiceMusicaAtual = indiceTrilha;
        transicaoMusicaCorrida = false;
        trechoCorridaEmLoop = false;
        transicaoEntraTrechoCorrida = false;
        transicaoVoltaInicioCorrida = false;
        tempoTrechoCorrida = 0.0f;
        tempoTransicaoCorrida = 0.0f;
        if (indiceMusicaAtual == 0 && IsMusicValid(musicaMenu))
        {
            musicaAtual = musicaMenu;
            musicaAtual.looping = true;
            SetMusicVolume(musicaAtual, 0.55f);
            SeekMusicStream(musicaAtual, 0.0f);
            PlayMusicStream(musicaAtual);
        }
        else if (indiceMusicaAtual == 1)
        {
            streamCorridaAtual = 0;
            if (IsMusicValid(musicasJogo[streamCorridaAtual]))
            {
                musicasJogo[streamCorridaAtual].looping = false;
                SetMusicVolume(musicasJogo[streamCorridaAtual], 0.55f);
                SeekMusicStream(musicasJogo[streamCorridaAtual], 0.0f);
                PlayMusicStream(musicasJogo[streamCorridaAtual]);
            }
        }
    }
    else if (indiceMusicaAtual == 0 && IsMusicValid(musicaAtual))
    {
        UpdateMusicStream(musicaAtual);
    }
    else if (indiceMusicaAtual == 1)
    {
        Music *atual = &musicasJogo[streamCorridaAtual];
        Music *proxima = &musicasJogo[1 - streamCorridaAtual];
        if (!IsMusicValid(*atual) || !IsMusicValid(*proxima)) return;

        UpdateMusicStream(*atual);
        if (trechoCorridaEmLoop) tempoTrechoCorrida += dt;
        float tempoAtual = GetMusicTimePlayed(*atual);
        if (!transicaoMusicaCorrida &&
            ((!trechoCorridaEmLoop && tempoAtual >= 6.0f - duracaoTransicaoCorrida) ||
             (trechoCorridaEmLoop && tempoAtual >= 7.0f - duracaoTransicaoCorrida)))
        {
            proxima->looping = false;
            SetMusicVolume(*proxima, 0.0f);
            bool voltaInicio = trechoCorridaEmLoop && tempoTrechoCorrida >= 30.0f;
            SeekMusicStream(*proxima, voltaInicio ? 0.0f : 6.0f);
            PlayMusicStream(*proxima);
            transicaoMusicaCorrida = true;
            transicaoEntraTrechoCorrida = !trechoCorridaEmLoop;
            transicaoVoltaInicioCorrida = voltaInicio;
            tempoTransicaoCorrida = 0.0f;
        }

        if (transicaoMusicaCorrida)
        {
            UpdateMusicStream(*proxima);
            tempoTransicaoCorrida += dt;
            float progresso = tempoTransicaoCorrida / duracaoTransicaoCorrida;
            if (progresso < 0.0f) progresso = 0.0f;
            if (progresso > 1.0f) progresso = 1.0f;
            SetMusicVolume(*atual, 0.55f * (1.0f - progresso));
            SetMusicVolume(*proxima, 0.55f * progresso);

            if (tempoTransicaoCorrida >= duracaoTransicaoCorrida)
            {
                StopMusicStream(*atual);
                streamCorridaAtual = 1 - streamCorridaAtual;
                SetMusicVolume(*proxima, 0.55f);
                if (transicaoEntraTrechoCorrida)
                {
                    trechoCorridaEmLoop = true;
                    tempoTrechoCorrida = 0.0f;
                }
                else if (transicaoVoltaInicioCorrida)
                {
                    trechoCorridaEmLoop = false;
                    tempoTrechoCorrida = 0.0f;
                }
                transicaoMusicaCorrida = false;
                transicaoEntraTrechoCorrida = false;
                transicaoVoltaInicioCorrida = false;
                tempoTransicaoCorrida = 0.0f;
            }
        }
    }
}

static void tocarSom(Sound som, float volume)
{
    if (!audioDisponivel || !IsSoundValid(som)) return;
    SetSoundVolume(som, volume);
    PlaySound(som);
}

void audioTocarClique(void)
{
    tocarSom(somClique, 0.42f);
}

void audioTocarDisparoDrone(void)
{
    tocarSom(somDisparoDrone, 0.62f);
}

void audioTocarColetaPonto(void)
{
    tocarSom(somColetaPonto, 0.55f);
}

void audioLiberar(void)
{
    if (!audioDisponivel) return;

    if (IsMusicValid(musicaMenu))
    {
        StopMusicStream(musicaMenu);
        UnloadMusicStream(musicaMenu);
    }
    for (int i = 0; i < 2; i++)
    {
        if (!IsMusicValid(musicasJogo[i])) continue;
        StopMusicStream(musicasJogo[i]);
        UnloadMusicStream(musicasJogo[i]);
    }
    if (IsSoundValid(somClique)) UnloadSound(somClique);
    if (IsSoundValid(somDisparoDrone)) UnloadSound(somDisparoDrone);
    if (IsSoundValid(somColetaPonto)) UnloadSound(somColetaPonto);
    CloseAudioDevice();
    audioDisponivel = false;
}
