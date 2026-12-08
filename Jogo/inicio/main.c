#include <stdio.h>
#include <raylib.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "jogo.h"
#include "colisao.h"
#include "audio/audio.h"
#include "video/video.h"
//Define a cor de fundo antes da imagem como "Padrão"
#define CINZA (Color){211, 211, 211, 255}
// O formato da tela em pixels.
#define larguraTela 1920
#define alturaTela 1080
#define QUANTIDADE_CENARIOS 8
#define DURACAO_CENARIOS_SEGUNDOS 180.0f
#define LARGURA_PAREDE 3000.0f
#define LARGURA_COLUNA_CENARIO 56.0f
#define MAX_RECORDES 10
#define MAX_PONTOS_CENARIO 48
#define MAX_DRONES 160
#define QUANTIDADE_BARREIRAS_ATAQUE 5
#define LARGURA_BARREIRA_DRONES 264.0f
#define TAMANHO_DRONE 88.0f
#define ESCALA_ROBO_DRONE 0.24f
#define ESPACAMENTO_BARREIRAS 900.0f
#define DISTANCIA_INICIAL_ROBO 320.0f

static char caminhoArquivo[1024];
static const char *const caminhosCenarios[QUANTIDADE_CENARIOS] = {
    "Jogo/Imagem Fundo/Cenarios/1794583971938.png",
    "Jogo/Imagem Fundo/Cenarios/1794583999052.png",
    "Jogo/Imagem Fundo/Cenarios/1794583998981.png",
    "Jogo/Imagem Fundo/Cenarios/1794583991106.png",
    "Jogo/Imagem Fundo/Cenarios/1794583994204.png",
    "Jogo/Imagem Fundo/Cenarios/1794583975891.png",
    "Jogo/Imagem Fundo/Cenarios/1794583983348.png",
    "Jogo/Imagem Fundo/Cenarios/1794583989366.png"
};
static Texture2D cenarios[QUANTIDADE_CENARIOS];
static Texture2D texturaPonto;
static float posicaoCenarios[QUANTIDADE_CENARIOS];
static float larguraCenarios[QUANTIDADE_CENARIOS];
static float larguraMundo = 0.0f;
static float tempoSequenciaCenarios = 0.0f;
static bool paredeAtiva = false;
static float posicaoParede = 0.0f;

typedef struct
{
    bool ativo;
    bool explodindo;
    float posX;
    float posY;
    float alvoX;
    float alvoY;
    float velocidadeX;
    float tempoExplosao;
    int indiceBarreira;
    bool chegouAoDestino;
} Drone;

typedef struct
{
    bool ativa;
    bool atingiuPersonagem;
    bool alta;
    float posX;
    float altura;
    int dronesNecessarios;
    int dronesCriados;
    int dronesAterrissados;
} BarreiraDrones;

typedef struct
{
    bool ativo;
    float posX;
    float posY;
} PontoColeta;

static Drone drones[MAX_DRONES];
static BarreiraDrones barreirasDrones[QUANTIDADE_BARREIRAS_ATAQUE];
static PontoColeta pontosCenario[MAX_PONTOS_CENARIO];
static float proximoPontoX = 1700.0f;
static float tempoAtaqueRobo = 8.0f;
static bool aproximandoRoboParaAtaque = false;
bool perseguindoProtagonistaAposDrones = false;
static float tempoAnimacaoAtaque = 0.0f;
static float tempoEntreDrones = 0.0f;
static float duracaoAtaqueRobo = 0.0f;
static float tempoAteSomDisparo = 0.0f;
static int dronesRestantes = 0;
static int direcaoAtaque = 1;
static float tempoLentidao = 0.0f;
static bool proximaBarreiraSuperior = true;

typedef enum
{
    TELA_MENU,
    TELA_RECORDES,
    TELA_JOGO
} TelaAtual;

static TelaAtual telaAtual = TELA_MENU;
int dificuldadeSelecionada = 1;
static const char *const nomesDificuldade[] = {"Facil", "Normal", "Dificil"};
static const float multiplicadoresDificuldade[] = {0.95f, 1.15f, 1.35f};
static float tempoPersonagemParadoDificil = 0.0f;
static bool escapouRobo = false;
static bool contagemRegressivaAtiva = false;
static float tempoContagemRegressiva = 0.0f;
static float tempoIndicacaoCorra = 0.0f;


typedef enum { TELA_INICIAL, JOGANDO, PAUSA } EstadoJogo;

typedef struct {
    EstadoJogo itens[10];
    int topo;
} Pilha;

void empilhar(Pilha *p, EstadoJogo estado) {
    if (p->topo < 9) p->itens[++p->topo] = estado;
}

void desempilhar(Pilha *p) {
    if (p->topo > 0) p->topo--;
}

EstadoJogo verTopo(Pilha *p) {
    return p->itens[p->topo];
}
// ----------------------------------------------------

static const char *resolverCaminhoDoAsset(const char *caminhoRelativo)
{
    const char *base = GetWorkingDirectory();
    if (base == NULL || base[0] == '\0') base = ".";
    snprintf(caminhoArquivo, sizeof(caminhoArquivo), "%s/%s", base, caminhoRelativo);
    return caminhoArquivo;
}

static int recordes[MAX_RECORDES];
static int quantidadeRecordes = 0;
static int pontuacaoPartida = 0;
static bool pontuacaoRegistrada = false;

static void ordenarRecordes(void)
{
    for (int i = 0; i < quantidadeRecordes - 1; i++)
    {
        for (int j = 0; j < quantidadeRecordes - i - 1; j++)
        {
            if (recordes[j] < recordes[j + 1])
            {
                int temporario = recordes[j];
                recordes[j] = recordes[j + 1];
                recordes[j + 1] = temporario;
            }
        }
    }
}

static void carregarRecordes(void)
{
    FILE *arquivo = fopen(resolverCaminhoDoAsset("Jogo/recordes_pontos.txt"), "r");
    if (arquivo == NULL) return;

    int pontuacao;
    while (quantidadeRecordes < MAX_RECORDES && fscanf(arquivo, "%d", &pontuacao) == 1)
    {
        if (pontuacao >= 0) recordes[quantidadeRecordes++] = pontuacao;
    }

    fclose(arquivo);
    ordenarRecordes();
}

static int buscarMenorRecorde(void)
{
    int indiceMenor = 0;
    for (int i = 1; i < quantidadeRecordes; i++)
    {
        if (recordes[i] < recordes[indiceMenor]) indiceMenor = i;
    }
    return indiceMenor;
}

static void salvarRecorde(int pontuacao)
{
    if (quantidadeRecordes < MAX_RECORDES)
    {
        recordes[quantidadeRecordes++] = pontuacao;
    }
    else
    {
        int indiceMenor = buscarMenorRecorde();
        if (pontuacao > recordes[indiceMenor]) recordes[indiceMenor] = pontuacao;
    }

    ordenarRecordes();

    FILE *arquivo = fopen(resolverCaminhoDoAsset("Jogo/recordes_pontos.txt"), "w");
    if (arquivo == NULL)
    {
        TraceLog(LOG_ERROR, "Nao foi possivel salvar Jogo/recordes_pontos.txt");
        return;
    }

    for (int i = 0; i < quantidadeRecordes; i++)
        fprintf(arquivo, "%d\n", recordes[i]);

    fclose(arquivo);
}

//Cria onde os personagens irão expalnar, com as posições x e y, raio e sua velocidade.
GameObject personagem = {1300.0f, 200.0f, 30.0f, 0.0f};
GameObject inimigo = {500.0f, 500.0f, 30.0f, 0.0f};
//Adiciona as variaveis para serem visual dentro dos parametros do Raylib
Texture2D personagemParado[2];
Texture2D animCorrendoProta[5];
Texture2D personagemPulando[4];
Texture2D animAgachandoProta[3];
Texture2D inimigoParado[1];
Texture2D animCorrendoRobo[3];
Texture2D inimigoPulando[2];
Texture2D animSoltandoDrone[4];
Texture2D droneTexturas[2];
bool ataqueRoboAtivo = false;
int frameAtaqueRobo = 0;
//Cria o tamanho dos personagens, Primeiro pelo raio, e depois a largura e altura da imagem png.
float escalaPersonagem = 0.30f;
float escalaInimigo = 0.40f;
float larguraPadraoPersonagem;
float alturaPadraoPersonagem;
float larguraPadraoInimigo;
float alturaPadraoInimigo;
//Os frames da animação por png iniciadas como 0.
int framePersonagem = 0;
int frameInimigo = 0;
float tempoAnimacaoPersonagem = 0.0f;
float tempoAnimacaoInimigo = 0.0f;
float tempoAterrissagem = 0.0f;
float tempoAterrissagemInimigo = 0.0f;
float tempoPuloInicioPersonagem = 0.0f;
float jumpBufferPersonagem = 0.0f;
float coyoteTimerPersonagem = 0.0f;
//Declara inicialmente as funções como falsas (permanecendo elas normais)
bool olhandoParaEsquerda = false;
bool olhandoParaEsquerdaRobo = false;
bool protagonistaCorrendo = false;
bool roboCorrendo = false;
bool isGroundedPersonagem = false;
bool isGroundedInimigo = false;
bool estavaNoAr = false;
bool estavaNoArInimigo = false;
bool gameOver = false;
//Cria o formato, coordenada x e y, largura e altura do piso.
Rectangle piso = {0.0f, 794.0f, 0.0f, 600.0f};
// A função prepara os recursos gráficos antes do loop principal.
// Ela carrega as imagens, remove cores do fundo e calcula as dimensões dos personagens.
void inicializarRecursos(void)
{
    for (int i = 0; i < QUANTIDADE_CENARIOS; i++)
    {
        cenarios[i] = LoadTexture(resolverCaminhoDoAsset(caminhosCenarios[i]));
        if (cenarios[i].id == 0)
        {
            TraceLog(LOG_ERROR, "Nao foi possivel carregar o cenario: %s", caminhosCenarios[i]);
            continue;
        }

        SetTextureFilter(cenarios[i], TEXTURE_FILTER_POINT);
        posicaoCenarios[i] = larguraMundo;
        larguraCenarios[i] = (float)cenarios[i].width * ((float)alturaTela / (float)cenarios[i].height);
        larguraMundo += larguraCenarios[i];
    }
    piso.x = 0.0f;
    piso.width = 1000000.0f;

    personagemParado[0] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens Prota/ParadoProta/AsDuasMaos.png"));
    personagemParado[1] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens Prota/ParadoProta/UmaMao.png"));

    animCorrendoProta[0] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens Prota/CorrendoProta/Run1.png"));
    animCorrendoProta[1] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens Prota/CorrendoProta/Run2.png"));
    animCorrendoProta[2] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens Prota/CorrendoProta/Run3.png"));
    animCorrendoProta[3] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens Prota/CorrendoProta/Run4.png"));
    animCorrendoProta[4] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens Prota/CorrendoProta/Run5.png"));

    personagemPulando[0] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens Prota/ProtaPulando/Pulo1.png"));
    personagemPulando[1] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens Prota/ProtaPulando/Pulo2.png"));
    personagemPulando[2] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens Prota/ProtaPulando/Pulo3.png"));
    personagemPulando[3] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens Prota/ProtaPulando/PUlo4.png"));

    animAgachandoProta[0] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens prota agachando/po1.png"));
    animAgachandoProta[1] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens prota agachando/po2.png"));
    animAgachandoProta[2] = LoadTexture(resolverCaminhoDoAsset("Jogo/imagens prota agachando/po5.png"));

    inimigoParado[0] = LoadTexture(resolverCaminhoDoAsset("Imagem Robo/RoboAndando/parado0.png"));

    animCorrendoRobo[0] = LoadTexture(resolverCaminhoDoAsset("Imagem Robo/RoboAndando/Run1.png"));
    animCorrendoRobo[1] = LoadTexture(resolverCaminhoDoAsset("Imagem Robo/RoboAndando/Run2.png"));
    animCorrendoRobo[2] = LoadTexture(resolverCaminhoDoAsset("Imagem Robo/RoboAndando/Run3.png"));

    inimigoPulando[0] = LoadTexture(resolverCaminhoDoAsset("Imagem Robo/RoboPulando/WhatsApp_Image_2026-09-24_at_22.15.34__5_-removebg-preview.png"));
    inimigoPulando[1] = LoadTexture(resolverCaminhoDoAsset("Imagem Robo/RoboPulando/WhatsApp_Image_2026-09-24_at_22.15.34__6_-removebg-preview.png"));

    animSoltandoDrone[0] = LoadTexture(resolverCaminhoDoAsset("Imagem Robo/ROboDrone/inicioD1.png"));
    animSoltandoDrone[1] = LoadTexture(resolverCaminhoDoAsset("Imagem Robo/ROboDrone/inicioD2.png"));
    animSoltandoDrone[2] = LoadTexture(resolverCaminhoDoAsset("Imagem Robo/ROboDrone/inicioD3.png"));
    animSoltandoDrone[3] = LoadTexture(resolverCaminhoDoAsset("Imagem Robo/ROboDrone/inicioD4.png"));
    droneTexturas[0] = LoadTexture(resolverCaminhoDoAsset("Imagem Robo/ROboDrone/Drone/D1.png"));
    droneTexturas[1] = LoadTexture(resolverCaminhoDoAsset("Imagem Robo/ROboDrone/Drone/D2.png"));
    texturaPonto = LoadTexture(resolverCaminhoDoAsset(
        "Imagem Pontos/Gemini_Generated_Image_nvhp8anvhp8anvhp (1).png"));
    if (texturaPonto.id == 0)
        TraceLog(LOG_WARNING, "Nao foi possivel carregar a gema de pontuacao.");
    else
        SetTextureFilter(texturaPonto, TEXTURE_FILTER_POINT);

    larguraPadraoPersonagem = personagemParado[0].width * escalaPersonagem;
    alturaPadraoPersonagem = personagemParado[0].height * escalaPersonagem;
    larguraPadraoInimigo = inimigoParado[0].width * escalaInimigo;
    alturaPadraoInimigo = inimigoParado[0].height * escalaInimigo;
    personagem.posY = piso.y - alturaPadraoPersonagem;
    isGroundedPersonagem = true;
    inimigo.posX = personagem.posX - larguraPadraoInimigo - DISTANCIA_INICIAL_ROBO;
    inimigo.posY = piso.y - alturaPadraoInimigo + 89.0f;
    olhandoParaEsquerdaRobo = false;

    personagem.largura = larguraPadraoPersonagem;
    personagem.altura = alturaPadraoPersonagem;

    inimigo.largura = larguraPadraoInimigo;
    inimigo.altura = alturaPadraoInimigo;
}
//Cria os loops dos vetores de animação.
void liberarRecursos(void)
{
    for (int i = 0; i < QUANTIDADE_CENARIOS; i++)
    {
        if (cenarios[i].id != 0) UnloadTexture(cenarios[i]);
    }
    if (texturaPonto.id != 0) UnloadTexture(texturaPonto);
    for (int i = 0; i < 2; i++) UnloadTexture(personagemParado[i]);
    for (int i = 0; i < 5; i++) UnloadTexture(animCorrendoProta[i]);
    for (int i = 0; i < 4; i++) UnloadTexture(personagemPulando[i]);
    for (int i = 0; i < 3; i++) UnloadTexture(animAgachandoProta[i]);
    for (int i = 0; i < 1; i++) UnloadTexture(inimigoParado[i]);
    for (int i = 0; i < 3; i++) UnloadTexture(animCorrendoRobo[i]);
    for (int i = 0; i < 2; i++) UnloadTexture(inimigoPulando[i]);
    for (int i = 0; i < 4; i++) UnloadTexture(animSoltandoDrone[i]);
    for (int i = 0; i < 2; i++) UnloadTexture(droneTexturas[i]);
}

static void desenharColunaCenario(float centroX)
{
    int largura = (int)LARGURA_COLUNA_CENARIO;
    int x = (int)roundf(centroX - LARGURA_COLUNA_CENARIO / 2.0f);
    DrawRectangle(x, 0, largura, alturaTela, (Color){12, 22, 33, 235});
    DrawRectangle(x + 7, 0, largura - 14, alturaTela, (Color){37, 57, 72, 245});
    DrawRectangle(x + 12, 0, 5, alturaTela, (Color){91, 128, 147, 220});
    DrawRectangle(x + 44, 0, 4, alturaTela, (Color){13, 27, 39, 255});

    for (int y = 110; y < alturaTela; y += 180)
    {
        DrawRectangle(x + 4, y, 48, 12, (Color){18, 31, 43, 255});
        DrawRectangle(x + 10, y + 3, 36, 3, (Color){104, 139, 154, 225});
    }
}

static void desenharCenarios(float centroCameraX)
{
    float metadeTela = (float)larguraTela / 2.0f;
    float limiteEsquerdo = centroCameraX - metadeTela;
    float limiteDireito = centroCameraX + metadeTela;
    int primeiroCiclo = (int)floorf(limiteEsquerdo / larguraMundo);
    int ultimoCiclo = (int)floorf(limiteDireito / larguraMundo);

    for (int ciclo = primeiroCiclo; ciclo <= ultimoCiclo; ciclo++)
    {
        for (int i = 0; i < QUANTIDADE_CENARIOS; i++)
        {
            if (cenarios[i].id == 0) continue;

            float posicaoX = (float)ciclo * larguraMundo + posicaoCenarios[i];
            Rectangle origem = {0.0f, 0.0f, (float)cenarios[i].width, (float)cenarios[i].height};
            Rectangle destino = {posicaoX, 0.0f, larguraCenarios[i], (float)alturaTela};
            DrawTexturePro(cenarios[i], origem, destino, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
        }
    }

}

static void desenharColunasCenarios(float centroCameraX)
{
    float metadeTela = (float)larguraTela / 2.0f;
    float limiteEsquerdo = centroCameraX - metadeTela;
    float limiteDireito = centroCameraX + metadeTela;
    int primeiroCiclo = (int)floorf(limiteEsquerdo / larguraMundo) - 1;
    int ultimoCiclo = (int)floorf(limiteDireito / larguraMundo) + 1;

    for (int ciclo = primeiroCiclo; ciclo <= ultimoCiclo; ciclo++)
    {
        for (int i = 0; i < QUANTIDADE_CENARIOS; i++)
        {
            if (cenarios[i].id == 0) continue;

            float posicaoEmenda = (float)ciclo * larguraMundo + posicaoCenarios[i] + larguraCenarios[i];
            if (posicaoEmenda < limiteEsquerdo - LARGURA_COLUNA_CENARIO / 2.0f ||
                posicaoEmenda > limiteDireito + LARGURA_COLUNA_CENARIO / 2.0f) continue;
            desenharColunaCenario(posicaoEmenda);
        }
    }
}

static void limitarPersonagensAoMundo(void)
{
    if (personagem.posX < 0.0f) personagem.posX = 0.0f;
    if (inimigo.posX < 0.0f) inimigo.posX = 0.0f;

    if (paredeAtiva)
    {
        float limitePersonagem = posicaoParede - personagem.largura;
        float limiteInimigo = posicaoParede - inimigo.largura;
        if (personagem.posX > limitePersonagem) personagem.posX = limitePersonagem;
        if (inimigo.posX > limiteInimigo) inimigo.posX = limiteInimigo;
    }
}

static void atualizarCamera(Camera2D *camera, float dt)
{
    float metadeTela = (float)larguraTela / 2.0f;
    float alvoX = personagem.posX + personagem.largura / 2.0f;
    if (alvoX < metadeTela) alvoX = metadeTela;

    float suavizacao = 1.0f - expf(-8.0f * dt);
    camera->target.x += (alvoX - camera->target.x) * suavizacao;
    camera->target.y = (float)alturaTela / 2.0f;
}

static void atualizarTempoCenarios(float dt)
{
    if (paredeAtiva) return;

    tempoSequenciaCenarios += dt;
    if (tempoSequenciaCenarios >= DURACAO_CENARIOS_SEGUNDOS)
    {
        paredeAtiva = true;
        posicaoParede = personagem.posX + personagem.largura + 720.0f;
    }
}

static bool criarDrone(float olhoX, float olhoY, float alvoX, float alvoY, int indiceBarreira)
{
    for (int i = 0; i < MAX_DRONES; i++)
    {
        if (drones[i].ativo) continue;

        drones[i].ativo = true;
        drones[i].explodindo = false;
        drones[i].posX = olhoX;
        drones[i].posY = olhoY;
        drones[i].alvoX = alvoX;
        drones[i].alvoY = alvoY;
        drones[i].velocidadeX = (float)GetRandomValue(2800, 3400);
        drones[i].tempoExplosao = 0.0f;
        drones[i].indiceBarreira = indiceBarreira;
        drones[i].chegouAoDestino = false;
        return true;
    }
    return false;
}

static void iniciarAtaqueRobo(void)
{
    ataqueRoboAtivo = true;
    frameAtaqueRobo = 0;
    tempoAnimacaoAtaque = 0.0f;
    tempoEntreDrones = 0.0f;
    duracaoAtaqueRobo = 0.0f;
    tempoAteSomDisparo = 0.0f;
    dronesRestantes = 0;
    direcaoAtaque = olhandoParaEsquerda ? -1 : 1;
    perseguindoProtagonistaAposDrones = false;
    for (int i = 0; i < MAX_DRONES; i++) drones[i].ativo = false;

    for (int i = 0; i < QUANTIDADE_BARREIRAS_ATAQUE; i++)
    {
        BarreiraDrones *barreira = &barreirasDrones[i];
        barreira->ativa = true;
        barreira->atingiuPersonagem = false;
        barreira->alta = proximaBarreiraSuperior;
        proximaBarreiraSuperior = !proximaBarreiraSuperior;
        barreira->posX = personagem.posX + (float)direcaoAtaque *
            (2300.0f + (float)i * ESPACAMENTO_BARREIRAS);
        barreira->dronesCriados = 0;
        barreira->dronesAterrissados = 0;

        int linhas;
        if (barreira->alta)
        {
            float passagem = alturaPadraoPersonagem / 2.0f + 4.0f;
            barreira->altura = piso.y - passagem;
            linhas = (int)ceilf(barreira->altura / TAMANHO_DRONE);
        }
        else
        {
            barreira->altura = 176.0f;
            linhas = 2;
        }
        barreira->dronesNecessarios = linhas * 3;
        dronesRestantes += barreira->dronesNecessarios;
    }

    aproximandoRoboParaAtaque = false;
    roboCorrendo = false;
}

static void criarDronesDaBarreira(void)
{
    if (dronesRestantes <= 0) return;

    int indiceBarreira = -1;
    for (int i = 0; i < QUANTIDADE_BARREIRAS_ATAQUE; i++)
    {
        if (barreirasDrones[i].dronesCriados < barreirasDrones[i].dronesNecessarios)
        {
            indiceBarreira = i;
            break;
        }
    }
    if (indiceBarreira < 0) return;

    BarreiraDrones *barreira = &barreirasDrones[indiceBarreira];
    float larguraRoboAtaque = 1620.0f * ESCALA_ROBO_DRONE;
    float alturaRoboAtaque = 1080.0f * ESCALA_ROBO_DRONE;
    float posXRoboAtaque = inimigo.posX - larguraRoboAtaque * 0.30f;
    float posYRoboAtaque = piso.y - alturaRoboAtaque;
    float olhoX = posXRoboAtaque + larguraRoboAtaque * (olhandoParaEsquerdaRobo ? 0.24f : 0.76f);
    float olhoY = posYRoboAtaque + alturaRoboAtaque * 0.38f;
    int coluna = barreira->dronesCriados % 3;
    int linha = barreira->dronesCriados / 3;
    float alvoX = barreira->posX + ((float)coluna - 1.0f) * TAMANHO_DRONE;
    float topoBarreira = barreira->alta ? 0.0f : piso.y - barreira->altura;
    float alvoY = topoBarreira + TAMANHO_DRONE / 2.0f + (float)linha * TAMANHO_DRONE;

    if (!criarDrone(olhoX, olhoY, alvoX, alvoY, indiceBarreira)) return;
    if (tempoAteSomDisparo <= 0.0f)
    {
        audioTocarDisparoDrone();
        tempoAteSomDisparo = 0.18f;
    }
    barreira->dronesCriados++;
    dronesRestantes--;
}

static Rectangle obterRetanguloBarreiraDrones(const BarreiraDrones *barreira)
{
    float passagem = alturaPadraoPersonagem / 2.0f + 4.0f;
    float topo = barreira->alta ? 0.0f : piso.y - barreira->altura;
    float altura = barreira->alta ? piso.y - passagem : barreira->altura;
    return (Rectangle){barreira->posX - LARGURA_BARREIRA_DRONES / 2.0f, topo,
                       LARGURA_BARREIRA_DRONES, altura};
}

static void atualizarAtaqueEDrones(float dt)
{
    if (tempoAteSomDisparo > 0.0f)
        tempoAteSomDisparo = fmaxf(0.0f, tempoAteSomDisparo - dt);

    if (tempoLentidao > 0.0f)
    {
        tempoLentidao -= dt;
        if (tempoLentidao < 0.0f) tempoLentidao = 0.0f;
    }

    if (ataqueRoboAtivo)
    {
        duracaoAtaqueRobo += dt;
        tempoAnimacaoAtaque += dt;
        while (tempoAnimacaoAtaque >= 0.30f)
        {
            tempoAnimacaoAtaque -= 0.30f;
            if (frameAtaqueRobo < 3) frameAtaqueRobo++;
        }

        if (frameAtaqueRobo >= 2)
        {
            tempoEntreDrones -= dt;
            while (tempoEntreDrones <= 0.0f && dronesRestantes > 0)
            {
                criarDronesDaBarreira();
                tempoEntreDrones += 0.015f;
            }
        }

        if (duracaoAtaqueRobo >= 2.4f)
        {
            ataqueRoboAtivo = false;
            dronesRestantes = 0;
            perseguindoProtagonistaAposDrones = true;
            tempoAtaqueRobo = (float)GetRandomValue(8, 14);
        }
    }
    else
    {
        if (aproximandoRoboParaAtaque)
        {
            float centroPersonagem = personagem.posX + personagem.largura / 2.0f;
            float centroRobo = inimigo.posX + inimigo.largura / 2.0f;
            if (centroPersonagem - centroRobo > 1700.0f)
            {
                inimigo.posX = personagem.posX - inimigo.largura - 700.0f;
                inimigo.posY = piso.y - alturaPadraoInimigo + 89.0f;
                inimigo.velocidadeY = 0.0f;
                isGroundedInimigo = true;
                centroRobo = inimigo.posX + inimigo.largura / 2.0f;
            }

            if (fabsf(centroPersonagem - centroRobo) <= 550.0f)
                iniciarAtaqueRobo();
        }
        else if (perseguindoProtagonistaAposDrones)
        {
            float distanciaCentros = fabsf((personagem.posX + personagem.largura / 2.0f) -
                                           (inimigo.posX + inimigo.largura / 2.0f));
            if (distanciaCentros <= 300.0f)
                perseguindoProtagonistaAposDrones = false;
        }
        else if (!perseguindoProtagonistaAposDrones)
        {
            tempoAtaqueRobo -= dt;
            if (tempoAtaqueRobo <= 0.0f && !gameOver)
                aproximandoRoboParaAtaque = true;
        }
    }

    for (int i = 0; i < MAX_DRONES; i++)
    {
        Drone *drone = &drones[i];
        if (!drone->ativo) continue;

        if (drone->explodindo)
        {
            drone->tempoExplosao -= dt;
            if (drone->tempoExplosao <= 0.0f) drone->ativo = false;
            continue;
        }

        float diferencaX = drone->alvoX - drone->posX;
        float diferencaY = drone->alvoY - drone->posY;
        float distancia = sqrtf(diferencaX * diferencaX + diferencaY * diferencaY);
        float deslocamento = drone->velocidadeX * dt;
        if (!drone->chegouAoDestino && distancia <= deslocamento)
        {
            drone->posX = drone->alvoX;
            drone->posY = drone->alvoY;
            drone->chegouAoDestino = true;
            if (drone->indiceBarreira >= 0 && drone->indiceBarreira < QUANTIDADE_BARREIRAS_ATAQUE)
                barreirasDrones[drone->indiceBarreira].dronesAterrissados++;
        }
        else if (!drone->chegouAoDestino && distancia > 0.0f)
        {
            drone->posX += diferencaX / distancia * deslocamento;
            drone->posY += diferencaY / distancia * deslocamento;
        }
    }

    for (int i = 0; i < QUANTIDADE_BARREIRAS_ATAQUE; i++)
    {
        BarreiraDrones *barreira = &barreirasDrones[i];
        if (!barreira->ativa || barreira->dronesAterrissados < barreira->dronesNecessarios) continue;

        Rectangle retanguloPersonagem = {personagem.posX, personagem.posY,
                                         personagem.largura, personagem.altura};
        if (!barreira->atingiuPersonagem &&
            CheckCollisionRecs(retanguloPersonagem, obterRetanguloBarreiraDrones(barreira)))
        {
            barreira->atingiuPersonagem = true;
            tempoLentidao = 1.0f;
        }

        bool passou = direcaoAtaque > 0
            ? personagem.posX > barreira->posX + LARGURA_BARREIRA_DRONES / 2.0f
            : personagem.posX + personagem.largura < barreira->posX - LARGURA_BARREIRA_DRONES / 2.0f;
        if (passou)
        {
            barreira->ativa = false;
            for (int indiceDrone = 0; indiceDrone < MAX_DRONES; indiceDrone++)
            {
                if (!drones[indiceDrone].ativo ||
                    drones[indiceDrone].indiceBarreira != i ||
                    drones[indiceDrone].explodindo) continue;
                drones[indiceDrone].explodindo = true;
                drones[indiceDrone].tempoExplosao = 0.42f;
            }
        }
    }
}

static void desenharDrones(void)
{
    for (int i = 0; i < MAX_DRONES; i++)
    {
        Drone *drone = &drones[i];
        if (!drone->ativo) continue;

        Texture2D textura = drone->explodindo ? droneTexturas[1] : droneTexturas[0];
        float escala = drone->explodindo ? 0.10f : TAMANHO_DRONE / (float)textura.width;
        float largura = textura.width * escala;
        float altura = textura.height * escala;
        Rectangle origem = {0.0f, 0.0f, direcaoAtaque > 0 ? -(float)textura.width : (float)textura.width, (float)textura.height};
        Rectangle destino = {drone->posX - largura / 2.0f, drone->posY - altura / 2.0f, largura, altura};
        DrawTexturePro(textura, origem, destino, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
    }
}

static void desenharParede(void)
{
    if (!paredeAtiva) return;

    Rectangle parede = {posicaoParede, 0.0f, LARGURA_PAREDE, (float)alturaTela};
    DrawRectangleRec(parede, (Color){37, 46, 56, 255});

    for (float x = posicaoParede; x < posicaoParede + LARGURA_PAREDE; x += 180.0f)
    {
        DrawRectangle((int)x, 0, 18, alturaTela, (Color){24, 31, 39, 255});
        DrawLine((int)x + 22, 0, (int)x + 22, alturaTela, (Color){91, 105, 117, 255});
    }

    for (int y = 110; y < alturaTela - 110; y += 180)
    {
        DrawRectangle((int)posicaoParede + 30, y, (int)LARGURA_PAREDE - 60, 8, (Color){66, 79, 91, 255});
    }

    DrawRectangle((int)posicaoParede, (int)piso.y - 72, (int)LARGURA_PAREDE, 72, (Color){105, 77, 35, 255});
    for (float x = posicaoParede + 12.0f; x < posicaoParede + LARGURA_PAREDE; x += 90.0f)
    {
        DrawRectangle((int)x, (int)piso.y - 72, 42, 72, (Color){224, 172, 55, 255});
    }
}

static void atualizarPontosCenario(void)
{
    for (int i = 0; i < MAX_PONTOS_CENARIO; i++)
    {
        PontoColeta *ponto = &pontosCenario[i];
        if (ponto->ativo && ponto->posX < personagem.posX - 300.0f)
            ponto->ativo = false;

        if (!ponto->ativo) continue;

        Rectangle areaPersonagem = {
            personagem.posX - 18.0f,
            personagem.posY - 18.0f,
            personagem.largura + 36.0f,
            personagem.altura + 36.0f
        };
        Rectangle areaPonto = {ponto->posX - 15.0f, ponto->posY - 15.0f, 30.0f, 30.0f};
        if (CheckCollisionRecs(areaPersonagem, areaPonto))
        {
            ponto->ativo = false;
            pontuacaoPartida += 10;
            audioTocarColetaPonto();
        }
    }

    while (proximoPontoX <= personagem.posX + (float)GetScreenWidth() + 1200.0f)
    {
        int slots[3] = {-1, -1, -1};
        int encontrados = 0;
        for (int i = 0; i < MAX_PONTOS_CENARIO && encontrados < 3; i++)
        {
            if (!pontosCenario[i].ativo) slots[encontrados++] = i;
        }
        if (encontrados < 3) break;

        int alturaInicial = GetRandomValue(0, 2);
        for (int i = 0; i < 3; i++)
        {
            PontoColeta *ponto = &pontosCenario[slots[i]];
            ponto->ativo = true;
            ponto->posX = proximoPontoX + (float)i * 72.0f;
            int nivelAltura = (alturaInicial + i) % 3;
            ponto->posY = piso.y - 115.0f - (float)nivelAltura * 82.0f;
        }
        proximoPontoX += 620.0f;
    }
}

static void desenharPontosCenario(void)
{
    for (int i = 0; i < MAX_PONTOS_CENARIO; i++)
    {
        const PontoColeta *ponto = &pontosCenario[i];
        if (!ponto->ativo) continue;

        if (texturaPonto.id != 0)
        {
            Rectangle origem = {320.0f, 320.0f, 384.0f, 384.0f};
            Rectangle destino = {ponto->posX - 34.0f, ponto->posY - 34.0f, 68.0f, 68.0f};
            DrawTexturePro(texturaPonto, origem, destino, (Vector2){0.0f, 0.0f}, 0.0f, WHITE);
        }
        else
        {
            DrawCircleV((Vector2){ponto->posX, ponto->posY}, 22.0f, (Color){255, 197, 50, 45});
            DrawCircleV((Vector2){ponto->posX, ponto->posY}, 14.0f, (Color){255, 190, 43, 255});
            DrawCircleV((Vector2){ponto->posX - 4.0f, ponto->posY - 5.0f}, 4.0f,
                        (Color){255, 246, 184, 255});
            DrawCircleLines((int)ponto->posX, (int)ponto->posY, 14.0f,
                            (Color){255, 230, 129, 255});
        }
    }
}

static Rectangle obterBotaoMenu(float centroY)
{
    float largura = fminf((float)GetScreenWidth() * 0.72f, 520.0f);
    return (Rectangle){((float)GetScreenWidth() - largura) / 2.0f, centroY - 38.0f, largura, 76.0f};
}

static bool botaoMenuFoiClicado(Rectangle botao)
{
    bool clicado = IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
                   CheckCollisionPointRec(GetMousePosition(), botao);
    if (clicado) audioTocarClique();
    return clicado;
}

static void reiniciarPartida(void)
{
    gameOver = false;
    pontuacaoPartida = 0;
    pontuacaoRegistrada = false;
    proximoPontoX = personagem.posX + 400.0f;
    for (int i = 0; i < MAX_PONTOS_CENARIO; i++)
        pontosCenario[i].ativo = false;
    tempoSequenciaCenarios = 0.0f;
    paredeAtiva = false;
    posicaoParede = 0.0f;
    escapouRobo = false;
    personagem.posX = 1300.0f;
    personagem.altura = alturaPadraoPersonagem;
    personagem.posY = piso.y - personagem.altura;
    personagem.velocidadeY = 0.0f;
    inimigo.posX = personagem.posX - inimigo.largura - DISTANCIA_INICIAL_ROBO;
    inimigo.posY = piso.y - alturaPadraoInimigo + 89.0f;
    inimigo.velocidadeY = 0.0f;
    olhandoParaEsquerda = false;
    olhandoParaEsquerdaRobo = false;
    isGroundedPersonagem = true;
    isGroundedInimigo = true;
    estavaNoAr = false;
    estavaNoArInimigo = false;
    tempoAterrissagem = 0.0f;
    tempoAterrissagemInimigo = 0.0f;
    tempoPuloInicioPersonagem = 0.0f;
    jumpBufferPersonagem = 0.0f;
    coyoteTimerPersonagem = 0.0f;
    framePersonagem = 0;
    frameInimigo = 0;
    tempoAnimacaoPersonagem = 0.0f;
    tempoAnimacaoInimigo = 0.0f;
    ataqueRoboAtivo = false;
    frameAtaqueRobo = 0;
    tempoAtaqueRobo = (float)GetRandomValue(8, 14);
    duracaoAtaqueRobo = 0.0f;
    aproximandoRoboParaAtaque = false;
    perseguindoProtagonistaAposDrones = false;
    tempoPersonagemParadoDificil = 0.0f;
    tempoLentidao = 0.0f;
    proximaBarreiraSuperior = true;
    dronesRestantes = 0;
    for (int i = 0; i < QUANTIDADE_BARREIRAS_ATAQUE; i++)
    {
        barreirasDrones[i].ativa = false;
        barreirasDrones[i].atingiuPersonagem = false;
    }
    for (int i = 0; i < MAX_DRONES; i++) drones[i].ativo = false;
}

static void desenharBotaoMenu(Rectangle botao, const char *texto)
{
    bool mouseSobre = CheckCollisionPointRec(GetMousePosition(), botao);
    Color fundo = mouseSobre ? (Color){37, 119, 150, 255} : (Color){18, 51, 72, 255};
    DrawRectangleRounded((Rectangle){botao.x, botao.y + 5.0f, botao.width, botao.height},
                         0.18f, 8, (Color){0, 0, 0, 90});
    DrawRectangleRounded(botao, 0.18f, 8, fundo);
    DrawRectangleRoundedLinesEx(botao, 0.18f, 8, 2.0f, (Color){104, 211, 235, 220});
    if (mouseSobre)
        DrawText(">", (int)(botao.x + 24), (int)(botao.y + (botao.height - 30.0f) / 2.0f),
                 30, (Color){170, 241, 248, 255});
    DrawText(texto, (GetScreenWidth() - MeasureText(texto, 30)) / 2,
             (int)(botao.y + (botao.height - 30.0f) / 2.0f), 30, RAYWHITE);
}

static void desenharTelaMenu(void)
{
    int largura = GetScreenWidth();
    int altura = GetScreenHeight();
    DrawRectangleGradientV(0, 0, largura, altura, (Color){9, 25, 45, 255}, (Color){3, 8, 18, 255});
    DrawCircle(largura - 150, 145, (float)altura * 0.19f, (Color){23, 70, 91, 55});
    DrawCircle(largura - 150, 145, (float)altura * 0.13f, (Color){20, 57, 78, 70});
    for (int x = 36; x < largura; x += 96)
        DrawLine(x, 0, x, altura, (Color){92, 161, 185, 12});

    Rectangle painel = {largura * 0.19f, altura * 0.29f, largura * 0.62f, altura * 0.52f};
    DrawRectangleRounded((Rectangle){painel.x + 8.0f, painel.y + 10.0f, painel.width, painel.height},
                         0.06f, 10, (Color){0, 0, 0, 100});
    DrawRectangleRounded(painel, 0.06f, 10, (Color){7, 20, 34, 235});
    DrawRectangleRoundedLinesEx(painel, 0.06f, 10, 2.0f, (Color){42, 116, 144, 190});

    const char *titulo = telaAtual == TELA_RECORDES ? "RECORDES DE PONTOS" : "FUGA TURBO";
    DrawText(titulo, (largura - MeasureText(titulo, 68)) / 2 + 3, (int)(altura * 0.105f) + 4, 68,
             (Color){0, 0, 0, 150});
    DrawText(titulo, (largura - MeasureText(titulo, 68)) / 2, (int)(altura * 0.105f), 68,
             (Color){104, 211, 235, 255});
    if (telaAtual == TELA_MENU)
    {
        const char *subtitulo = "CORRA  |  PULE  |  SOBREVIVA";
        DrawText(subtitulo, (largura - MeasureText(subtitulo, 21)) / 2,
                 (int)(altura * 0.205f), 21, (Color){177, 207, 220, 255});
        DrawRectangle((largura - 74) / 2, (int)(altura * 0.255f), 74, 4,
                      (Color){87, 206, 225, 255});
    }

    if (telaAtual == TELA_RECORDES)
    {
        if (quantidadeRecordes == 0)
        {
            const char *semRecordes = "Nenhuma pontuacao registrada";
            DrawText(semRecordes, (largura - MeasureText(semRecordes, 30)) / 2,
                     (int)(altura * 0.38f), 30, RAYWHITE);
        }
        else
        {
            int totalExibido = quantidadeRecordes < 10 ? quantidadeRecordes : 10;
            for (int i = 0; i < totalExibido; i++)
            {
                const char *linha = TextFormat("%02d.  %d pontos", i + 1, recordes[i]);
                DrawText(linha, (largura - MeasureText(linha, 28)) / 2,
                         (int)(altura * 0.30f) + i * 42, 28, RAYWHITE);
            }
        }

        Rectangle voltar = obterBotaoMenu((float)altura * 0.86f);
        desenharBotaoMenu(voltar, "Voltar");
        return;
    }

    Rectangle jogar = obterBotaoMenu((float)altura * 0.43f);
    Rectangle dificuldade = obterBotaoMenu((float)altura * 0.56f);
    Rectangle verRecordes = obterBotaoMenu((float)altura * 0.69f);
    desenharBotaoMenu(jogar, "PLAY");
    desenharBotaoMenu(dificuldade,
                      TextFormat("Dificuldade: %s  < / >", nomesDificuldade[dificuldadeSelecionada]));
    desenharBotaoMenu(verRecordes, "Ver recordes");
    const char *ajuda = "Use as setas para correr, pule com cima e role com baixo";
    DrawText(ajuda, (largura - MeasureText(ajuda, 20)) / 2, (int)(altura * 0.84f), 20, LIGHTGRAY);
}

int main(void)
{
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_MAXIMIZED);
    InitWindow(larguraTela, alturaTela, "Fuga Turbo: Corrida contra o Robo");
    SetRandomSeed((unsigned int)time(NULL));
    MaximizeWindow();
    SetTargetFPS(60);
    videoExecutarIntroducao("Video Inicial/gemini_generated_video_e4153368.mp4");
    audioInicializar();
    inicializarRecursos();
    carregarRecordes();

    Camera2D camera = {0};
    camera.offset = (Vector2){larguraTela / 2.0f, alturaTela / 2.0f};
    camera.target = (Vector2){personagem.posX + personagem.largura / 2.0f, alturaTela / 2.0f};
    camera.zoom = 1.0f;

    while (!WindowShouldClose())
    {
        // dt representa o tempo desde o último quadro e deixa o movimento independente do FPS.
        float dtReal = GetFrameTime();
        float dt = dtReal;
        if (telaAtual == TELA_MENU)
        {
            Rectangle jogar = obterBotaoMenu((float)GetScreenHeight() * 0.43f);
            Rectangle dificuldade = obterBotaoMenu((float)GetScreenHeight() * 0.56f);
            Rectangle verRecordes = obterBotaoMenu((float)GetScreenHeight() * 0.69f);

            if (IsKeyPressed(KEY_LEFT))
                dificuldadeSelecionada = (dificuldadeSelecionada + 2) % 3;
            else if (IsKeyPressed(KEY_RIGHT) || botaoMenuFoiClicado(dificuldade))
                dificuldadeSelecionada = (dificuldadeSelecionada + 1) % 3;
            if (IsKeyPressed(KEY_ENTER) || botaoMenuFoiClicado(jogar))
            {
                if (gameOver)
                {
                    reiniciarPartida();
                    camera.target.x = personagem.posX + personagem.largura / 2.0f;
                }
                telaAtual = TELA_JOGO;
                contagemRegressivaAtiva = true;
                tempoContagemRegressiva = 3.0f;
                tempoIndicacaoCorra = 0.0f;
            }
            else if (botaoMenuFoiClicado(verRecordes))
                telaAtual = TELA_RECORDES;
        }
        else if (telaAtual == TELA_RECORDES)
        {
            Rectangle voltar = obterBotaoMenu((float)GetScreenHeight() * 0.86f);
            if (IsKeyPressed(KEY_ESCAPE) || botaoMenuFoiClicado(voltar))
                telaAtual = TELA_MENU;
        }

        if (telaAtual == TELA_JOGO && gameOver)
        {
            Rectangle voltarMenu = obterBotaoMenu((float)GetScreenHeight() * 0.84f);
            if (IsKeyPressed(KEY_ESCAPE) || botaoMenuFoiClicado(voltarMenu))
                telaAtual = TELA_MENU;
        }

        int trilhaDesejada = telaAtual == TELA_JOGO ? 1 : telaAtual == TELA_MENU ? 0 : -1;
        audioAtualizarMusica(trilhaDesejada, dtReal);

        if (telaAtual == TELA_JOGO && contagemRegressivaAtiva)
        {
            tempoContagemRegressiva -= dtReal;
            if (tempoContagemRegressiva <= 0.0f)
            {
                tempoContagemRegressiva = 0.0f;
                contagemRegressivaAtiva = false;
                tempoIndicacaoCorra = 0.9f;
            }
        }
        else if (telaAtual == TELA_JOGO && tempoIndicacaoCorra > 0.0f)
        {
            tempoIndicacaoCorra -= dtReal;
        }

        if (telaAtual != TELA_JOGO)
        {
            BeginDrawing();
            ClearBackground((Color){4, 10, 20, 255});
            desenharTelaMenu();
            EndDrawing();
            continue;
        }

        dt *= multiplicadoresDificuldade[dificuldadeSelecionada];
        float v = 500.0f * dt;
        float progressoPercurso = fminf(tempoSequenciaCenarios / DURACAO_CENARIOS_SEGUNDOS, 1.0f);
        float aumentoVelocidadeDificil = dificuldadeSelecionada == 2
            ? 1.0f + progressoPercurso * 0.8f
            : 1.0f;

        if (gameOver && IsKeyPressed(KEY_R))
        {
            reiniciarPartida();
            camera.target.x = personagem.posX + personagem.largura / 2.0f;
        }

        if (!gameOver && !contagemRegressivaAtiva)
        {
            atualizarTempoCenarios(dt);
            if (tempoPuloInicioPersonagem > 0.0f) tempoPuloInicioPersonagem -= dt;

            if (IsKeyPressed(KEY_UP)) jumpBufferPersonagem = 0.12f;
            if (jumpBufferPersonagem > 0.0f)
            {
                jumpBufferPersonagem -= dt;
                if (jumpBufferPersonagem < 0.0f) jumpBufferPersonagem = 0.0f;
            }

            if (isGroundedPersonagem) coyoteTimerPersonagem = 0.10f;
            else
            {
                coyoteTimerPersonagem -= dt;
                if (coyoteTimerPersonagem < 0.0f) coyoteTimerPersonagem = 0.0f;
            }

            atualizarAtaqueEDrones(dt);

            float multiplicadorVelocidade = tempoLentidao > 0.0f ? 0.20f : 1.0f;
            if (dificuldadeSelecionada == 2)
                multiplicadorVelocidade *= 1.25f * aumentoVelocidadeDificil;
            float posXAnteriorPersonagem = personagem.posX;
            atualizarPersonagem(dt, v * multiplicadorVelocidade);
            atualizarPontosCenario();
            for (int i = 0; i < QUANTIDADE_BARREIRAS_ATAQUE; i++)
            {
                BarreiraDrones *barreira = &barreirasDrones[i];
                if (!barreira->ativa || barreira->dronesAterrissados < barreira->dronesNecessarios) continue;
                Rectangle retanguloPersonagem = {personagem.posX, personagem.posY,
                                                 personagem.largura, personagem.altura};
                Rectangle retanguloBarreira = obterRetanguloBarreiraDrones(barreira);
                if (CheckCollisionRecs(retanguloPersonagem, retanguloBarreira))
                {
                    if (posXAnteriorPersonagem + personagem.largura <= retanguloBarreira.x)
                        personagem.posX = retanguloBarreira.x - personagem.largura;
                    else if (posXAnteriorPersonagem >= retanguloBarreira.x + retanguloBarreira.width)
                        personagem.posX = retanguloBarreira.x + retanguloBarreira.width;
                }
            }
            if (dificuldadeSelecionada == 2 &&
                fabsf(personagem.posX - posXAnteriorPersonagem) < 0.1f)
            {
                tempoPersonagemParadoDificil += dtReal;
                if (tempoPersonagemParadoDificil >= 1.0f)
                {
                    inimigo.posX = personagem.posX - inimigo.largura;
                    inimigo.posY = personagem.posY;
                    gameOver = true;
                }
            }
            else
            {
                tempoPersonagemParadoDificil = 0.0f;
            }

            float impulsoAproximacaoRobo = dificuldadeSelecionada == 2
                ? 1.5f * aumentoVelocidadeDificil
                : 1.0f;
            if (aproximandoRoboParaAtaque || perseguindoProtagonistaAposDrones)
                impulsoAproximacaoRobo *= 1.4f;
            if (!gameOver) atualizarInimigo(dt, v * impulsoAproximacaoRobo);
            limitarPersonagensAoMundo();
        }

        if (!gameOver && paredeAtiva && tempoSequenciaCenarios >= DURACAO_CENARIOS_SEGUNDOS)
        {
            escapouRobo = true;
            gameOver = true;
        }

        if (gameOver && !pontuacaoRegistrada)
        {
            salvarRecorde(pontuacaoPartida);
            pontuacaoRegistrada = true;
        }

        atualizarCamera(&camera, dt);

        BeginDrawing();
        ClearBackground(BLACK);
        BeginMode2D(camera);
        desenharCenarios(camera.target.x);
        desenharParede();
        desenharPontosCenario();
        desenharPersonagem();
        if (!contagemRegressivaAtiva) desenharInimigo();
        desenharDrones();
        desenharColunasCenarios(camera.target.x);
        EndMode2D();
        int larguraTelaAtual = GetScreenWidth();
        Rectangle painelPontos = {18.0f, 16.0f, 260.0f, 70.0f};
        DrawRectangleRounded(painelPontos, 0.18f, 8, (Color){4, 17, 29, 215});
        DrawRectangleRoundedLinesEx(painelPontos, 0.18f, 8, 2.0f, (Color){85, 195, 220, 210});
        DrawText("PONTOS", 34, 22, 16, (Color){160, 207, 220, 255});
        DrawText(TextFormat("%06d", pontuacaoPartida), 32, 39, 36, (Color){255, 215, 91, 255});
        const char *controles = "Setas: mover | Cima: pular | Baixo: abaixar";
        DrawText(controles, larguraTelaAtual - MeasureText(controles, 18) - 18, 18, 18, WHITE);
        if (paredeAtiva) DrawText("SAIDA DISPONIVEL", 22, 94, 20, YELLOW);
        int indiceBarreiraMaisProxima = -1;
        float distanciaBarreiraMaisProxima = INFINITY;
        for (int i = 0; i < QUANTIDADE_BARREIRAS_ATAQUE; i++)
        {
            if (!barreirasDrones[i].ativa) continue;
            float distancia = fabsf(barreirasDrones[i].posX - personagem.posX);
            if (distancia < distanciaBarreiraMaisProxima)
            {
                distanciaBarreiraMaisProxima = distancia;
                indiceBarreiraMaisProxima = i;
            }
        }
        if (indiceBarreiraMaisProxima >= 0)
        {
            const char *instrucaoBarreira = barreirasDrones[indiceBarreiraMaisProxima].alta
                ? "Barreira alta: segure BAIXO + direcao para rolar por baixo"
                : "Barreira baixa: pule para passar por cima";
            DrawText(instrucaoBarreira, 22, 124, 20, (Color){65, 205, 235, 255});
        }
        if (contagemRegressivaAtiva || tempoIndicacaoCorra > 0.0f)
        {
            int largura = GetScreenWidth();
            int altura = GetScreenHeight();
            DrawRectangle(0, 0, largura, altura, (Color){0, 7, 18, 175});
            DrawCircle(largura / 2, altura / 2, fminf((float)largura, (float)altura) * 0.20f,
                       (Color){26, 119, 147, 45});
            const char *chamada = contagemRegressivaAtiva
                ? TextFormat("%d", (int)ceilf(tempoContagemRegressiva))
                : "CORRA";
            int tamanho = contagemRegressivaAtiva ? 190 : 104;
            Color cor = contagemRegressivaAtiva
                ? (Color){246, 249, 255, 255}
                : (Color){111, 244, 173, 255};
            DrawText(chamada, (largura - MeasureText(chamada, tamanho)) / 2 + 5,
                     altura / 2 - tamanho / 2 + 6, tamanho, (Color){0, 0, 0, 160});
            DrawText(chamada, (largura - MeasureText(chamada, tamanho)) / 2,
                     altura / 2 - tamanho / 2, tamanho, cor);
            if (contagemRegressivaAtiva)
            {
                const char *preparacao = "PREPARE-SE";
                DrawText(preparacao, (largura - MeasureText(preparacao, 28)) / 2,
                         altura / 2 + 125, 28, (Color){179, 218, 234, 255});
            }
        }
        if (gameOver)
        {
            int largura = GetScreenWidth();
            int altura = GetScreenHeight();
            Rectangle painelFim = {largura * 0.30f, altura * 0.23f, largura * 0.40f, altura * 0.62f};
            DrawRectangle(0, 0, largura, altura, (Color){0, 0, 0, 205});
            DrawRectangleRounded(painelFim, 0.06f, 10, (Color){7, 19, 32, 245});
            DrawRectangleRoundedLinesEx(painelFim, 0.06f, 10, 2.0f, (Color){75, 141, 164, 220});
            const char *mensagemGameOver = escapouRobo ? "FIM!" : "GAME OVER";
            const char *mensagemReiniciar = "R para tentar novamente";
            Color corResultado = escapouRobo
                ? (Color){111, 244, 173, 255}
                : (Color){255, 104, 110, 255};
            DrawText(mensagemGameOver, (largura - MeasureText(mensagemGameOver, 64)) / 2,
                     (int)(altura * 0.285f), 64, corResultado);
            if (escapouRobo)
            {
                const char *mensagemVitoria = "Você conseguiu escapar do robô!";
                DrawText(mensagemVitoria, (largura - MeasureText(mensagemVitoria, 30)) / 2,
                         (int)(altura * 0.37f), 30, (Color){179, 218, 234, 255});
            }
            const char *pontosDaPartida = TextFormat("Pontos: %d", pontuacaoPartida);
            DrawText(pontosDaPartida, (largura - MeasureText(pontosDaPartida, 32)) / 2,
                     (int)(altura * (escapouRobo ? 0.43f : 0.39f)),
                     32, (Color){255, 215, 91, 255});
            DrawText("Recordes de pontos", (largura - MeasureText("Recordes de pontos", 24)) / 2,
                     (int)(altura * (escapouRobo ? 0.49f : 0.45f)),
                     24, (Color){255, 211, 105, 255});
            for (int i = 0; i < quantidadeRecordes && i < 5; i++)
            {
                const char *linhaRecorde = TextFormat("%d. %d pontos", i + 1, recordes[i]);
                DrawText(linhaRecorde, (largura - MeasureText(linhaRecorde, 22)) / 2,
                         (int)(altura * (escapouRobo ? 0.53f : 0.49f)) + i * 30, 22, WHITE);
            }
            DrawText(mensagemReiniciar, (largura - MeasureText(mensagemReiniciar, 20)) / 2,
                     (int)(altura * 0.70f), 20, LIGHTGRAY);
            Rectangle voltarMenu = obterBotaoMenu((float)altura * 0.80f);
            desenharBotaoMenu(voltarMenu, "Voltar ao menu");
        }
        EndDrawing();
    }
    // --- USO DA PILHA ADICIONADA PELA SUA AMIGA ---
    Pilha pilha = { {TELA_INICIAL}, 0 };
    EstadoJogo atual = verTopo(&pilha);
    (void)atual;
    empilhar(&pilha, JOGANDO);
    desempilhar(&pilha);
    // ----------------------------------------------

    liberarRecursos();
    audioLiberar();
    CloseWindow();
    return 0;
}