# Projeto-Jogo

Este projeto foi ajustado para funcionar em qualquer máquina, sem depender do caminho absoluto do seu computador.

## Como rodar

### Linux

No terminal, na raiz do projeto:

```bash
./run_jogo.sh
```

### Windows

Na pasta do projeto, clique duas vezes em:

```bat
run_jogo.bat
```

Se preferir compilar pela linha de comando no Windows com MinGW:

```bat
gcc -Wall -Wextra -g3 "Jogo\inicio\main.c" "Jogo\inicio\audio\audio.c" "Jogo\inicio\Prota.c" "Jogo\inicio\Robo.c" "Jogo\inicio\colisao.c" -o "Jogo\inicio\output\Principais_Funcoes.exe" -I"Jogo" -lraylib -lopengl32 -lgdi32 -lwinmm
"Jogo\inicio\output\Principais_Funcoes.exe"
```

## Organização do código

- `Jogo/inicio/main.c`: fluxo principal, telas e lógica da partida.
- `Jogo/inicio/audio/`: inicialização, reprodução e liberação das músicas e efeitos sonoros.
- `Jogo/inicio/Prota.c` e `Jogo/inicio/Robo.c`: lógica e animações dos personagens.
- `Jogo/inicio/colisao.c`: funções de colisão.

Compile pelo `run_jogo.sh` no Linux ou `run_jogo.bat` no Windows para incluir automaticamente os módulos.

## Recursos do jogo

- O percurso começa no cenário 2; o cenário 1 foi removido da sequência.
- A faixa Green Hill Zone toca no menu; a música da corrida começa do início, repete apenas o trecho entre 6 e 7 segundos por 30 segundos e depois volta ao início.
- Ao iniciar, a música troca para a trilha acelerada; uma contagem central de 3 segundos termina com "CORRA".
- Colete as gemas pelo caminho para ganhar pontos; a pontuação fica no canto superior esquerdo e os recordes de pontos são salvos em `Jogo/recordes_pontos.txt`.
- O jogo não exibe a contagem de tempo restante do percurso e toca um efeito sonoro quando o robô dispara os drones.
- As músicas ficam na pasta `musica Jogo/`; mantenha os dois arquivos MP3 junto do projeto ao executá-lo.
- No menu, use esquerda/direita para trocar a dificuldade e Enter para jogar.
- Após perder, pressione R para tentar novamente ou use Escape/o botão para voltar ao menu.

## O que foi corrigido

- remoção de caminhos absolutos do tipo `/home/usuario/...`
- uso de caminhos relativos ao projeto
- scripts prontos para Linux e Windows
- execução mais simples para o time compartilhar o mesmo projeto
