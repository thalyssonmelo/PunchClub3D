# Punch Club 3D

**Trabalho Final de Computação Gráfica:** jogo de boxe estratégico em **primeira pessoa**, feito em C++ com OpenGL e GLUT.

O mundo é **3D**, com **jogabilidade 2D** focada em precisão, leitura visual, gerenciamento de estamina e tempo de execução no plano entre os dois lutadores: você controla guarda alta/baixa, esquiva lateral, abaixamento e quatro tipos distintos de golpes cadenciados.

![luta](screenshots/02_luta.png)

---

## Como compilar e executar

### Linux (Ubuntu/Debian)
```bash
sudo apt install g++ make freeglut3-dev
make
./punchclub3d
```

### Windows (MSYS2 / MinGW, recomendado)
```bash
pacman -S mingw-w64-x86_64-gcc mingw-w64-x86_64-freeglut make
make
./punchclub3d.exe
```

### Windows (Visual Studio / CLion com CMake + vcpkg)
```bash
vcpkg install freeglut
cmake -B build -DCMAKE_TOOLCHAIN_FILE=<vcpkg>/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

### macOS
`make` (usa o GLUT e o OpenGL do sistema).

- Para compilar **sem áudio**, use `make NO_AUDIO=1`.
- `make test` roda o teste automático de colisões, que não precisa de janela.

---

## Controles

| Ação | Tecla |
|---|---|
| Soco esquerdo / direito | **J** / **L** (ou clique esquerdo / direito) |
| Direto | soco parado |
| Gancho | segurar **A** ou **D** + soco |
| Uppercut | segurar **W** + soco |
| Golpe no corpo | segurar **S** + soco |
| Guarda alta / baixa | **Espaço** / **Espaço + S** |
| Inclinar (esquiva lateral) | **A** / **D** |
| Abaixar | **S** |
| Fúria | **F** (quando a barra enche) |
| Pausa | **P** ou **ESC** (Q sai) |
| Barra de controles | **H** |
| Som liga/desliga | **M** |
| Volume (geral, efeitos, torcida) | menu **Opções** ou na **pausa**: W/S escolhe, A/D ajusta (salvo em `punchclub3d_opcoes.txt`) |

**Teclas para a apresentação dos recursos gráficos**

| Tecla | Recurso |
|---|---|
| **F1** | painel de depuração (FPS, estado da IA, previsão de Markov, culling) |
| **F2** | sombras planares liga/desliga |
| **F3** | neblina liga/desliga |
| **F4** | sombreamento suave (Gouraud) ou flat |
| **F5** | texturas liga/desliga |
| **F6** | iluminação liga/desliga |
| **F7** | modo aramado (wireframe) |
| **F8** | cones de luz liga/desliga |
| **F9** | modo PS1 liga/desliga (cena 3D em 240 linhas ampliada com `GL_NEAREST`, sombreamento flat, sem especular) |

---

## Mecânicas

### Golpes cadenciados e defesa (com detecção de colisões real)
Cada golpe possui **animação biomecânica individual** (rotação de tronco, mudança de nível, posição do cotovelo via IK e pronação/supinação do punho) e cadência própria em três fases: **preparo, extensão e recolhimento**. Durante o preparo, a **única indicação** do ataque adversário é a **cor das luvas**: branco para direto, amarelo para gancho, vermelho para uppercut e azul para golpe no corpo. O golpe é lançado na direção onde você **estava quando o preparo começou**.

A tabela abaixo foi gerada pelo teste automático (`make test`), que simula cada golpe contra cada postura usando as esferas de colisão:

| Golpe | parado | guarda alta | guarda baixa | inclinar | abaixar |
|---|---|---|---|---|---|
| Direto | acerta | **bloqueia** | acerta | **esquiva** | **esquiva** |
| Gancho | acerta | **bloqueia** | acerta | **esquiva** | **esquiva** |
| Uppercut | acerta | **bloqueia** (gasta muito fôlego) | acerta | **esquiva** | acerta o peito |
| Corpo | acerta | acerta | **bloqueia** | acerta | acerta |

### Mecânicas estratégicas
- **Contra-ataque:** esquivar de um golpe abre uma janela de contra-ataque com dano **x1,45**. A mira fica dourada para indicar a janela.
- **Aparar (bloqueio perfeito):** levantar a guarda menos de 0,18 s antes do impacto deixa o atacante atordoado.
- **Exposição:** errar um soco consome estamina e deixa quem atacou exposto (**x1,20** de dano recebido).
- **Estamina rigorosa:** a recuperação é lenta e exige pausas entre combinações. Quando a estamina chega a **zero**, o jogador **não pode desferir golpes nem causar dano** até recuperar o fôlego mínimo, e a guarda pode quebrar sob pressão.
- **Fúria gradual:** a barra evolui gradualmente ao conectar golpes limpos, contra-ataques, bloqueios perfeitos e esquivas. **Sofrer um knockdown zera completamente toda a fúria acumulada**, exigindo recomeçar a evolução da barra.
- **Knockdowns progressivos e lutas equilibradas:** cada luta tem **3 rounds de 60 segundos** e vida ampliada para combates mais longos e estratégicos. Para levantar antes do 10, clique rapidamente ou pressione **J** / **L** — o **2º e o 3º knockdowns exigem significativamente mais cliques** que o primeiro, e a 4ª queda resulta em nocaute técnico.
- **Treino exclusivo com Manoplas:** modo dedicado de treinamento com o treinador para praticar combinações, reflexos e leitura das cores das luvas.

---

## Requisitos do trabalho → onde estão no código

| Requisito | Implementação | Arquivo |
|---|---|---|
| **Jogo 3D com jogabilidade 2D em janela GLUT** | Câmera em primeira pessoa e combate no plano entre os lutadores | `main.cpp`, `Game.cpp` |
| **Detecção de colisões** | Esferas para cabeça, tronco, luvas e antebraços. Detecção **contínua** (*swept sphere*: segmento do movimento da luva x esfera, soma de Minkowski), que evita o "tunelamento" com socos rápidos. Colisão também com o saco de pancadas e com as manoplas | `Collision.h`, `Combat.cpp` |
| **Inteligência Artificial** | **Máquina de estados** (Neutro, Atacando, Defendendo, Recuperando, Atordoado, Caído). **Percepção com tempo de reação** e leitura do golpe. **Cadeia de Markov** que prevê o próximo golpe do jogador e antecipa a defesa. **UCB1 (bandido multi-braços)** para escolher os golpes que funcionam contra você. Detecção do hábito de contra-atacar. 5 personalidades diferentes | `AI.cpp` |
| **Iluminação** | Holofote (spotlight) com atenuação, luz direcional de preenchimento, contra-luz pontual e **flashes de câmera** dinâmicos. Materiais com brilho especular, luz emissiva no brilho das luvas | `Scene.cpp` (`setupLights`, `mat`) |
| **Sombreamento** | Gouraud ou flat (F4). Pisos subdivididos em grade para o cone do holofote aparecer com iluminação por vértice. `GL_NORMALIZE` | `Scene.cpp` |
| **Texturas** | 10 texturas **procedurais** (lona com logotipo, saia do ringue com texto, torcida, madeira, couro, saco, asfalto, grama, faixa, concreto). Ruído fractal, fonte bitmap própria, **mipmaps** e `GL_MODULATE` | `Textures.cpp` |
| **Visibilidade** | Z-buffer, back-face culling, **descarte por frustum** da arquibancada (o F1 mostra quantas seções foram desenhadas), neblina e planos de recorte (`glClipPlane`) no cabelo | `Scene.cpp` |
| **Sombras** | Sombras planares projetadas (matriz de sombra) com **stencil buffer**: só sobre a lona, sem mistura dupla | `Scene.cpp` (`shadowMatrix`, `beginShadow`) |
| **Modelagem hierárquica / animação** | Lutadores **low-poly facetados** modelados à mão (malhas de anéis para cabeça, tronco e calção, prismas nos membros, luvas facetadas, normal por face) e montados por articulações. Marcas de machucado aparecem conforme a vida cai (hematoma, corte, olho inchado, nariz sangrando). Braços e pernas com **cinemática inversa de 2 ossos**, reação da cabeça com mola amortecida e trajetórias dos golpes por **curvas de Bézier** | `Scene.cpp`, `Fighter.cpp` |
| **Bibliotecas complementares** | **miniaudio** (áudio). Os efeitos são **sintetizados em tempo de execução** (osciladores, ruído filtrado, envelopes). A torcida usa gravações reais em MP3 (`assets/sons/`), decodificadas pelo miniaudio; sem os arquivos, o jogo volta para o som sintetizado | `Audio.cpp`, `third_party/miniaudio.h` |
| Transparência | Cones de luz aditivos, partículas de suor, HUD com alfa e vinhetas | `Scene.cpp`, `Hud.cpp` |

## Estrutura

```
src/
  main.cpp        janela GLUT, callbacks, laço de tempo
  Game.*          estados (menu, academia, luta, treinos), carreira, câmera, entrada
  Fighter.*       lutador: atributos, postura, máquina de estados dos golpes
  Combat.*        resolução de golpes (colisão + dano)
  Collision.h     testes de colisão (esfera x esfera, esfera varrida)
  AI.*            IA do adversário
  Scene.*         renderização 3D
  Hud.*           interface 2D em pixel art (fonte bitmap 5x7 própria com acentos, barras, telas)
  Textures.*      texturas procedurais
  Audio.*         síntese e reprodução de som
tests/combat_test.cpp   teste automático das colisões
third_party/miniaudio.h biblioteca de áudio (domínio público / MIT-0)
assets/sons/            gravações da torcida (CC-BY 4.0, veja Créditos)
```

## Créditos
- miniaudio, de David Reid (domínio público / MIT-0): https://miniaud.io
- freeglut / OpenGL / GLU
- Sons da torcida: "Free Crowd Cheering Sounds", de Gregor Quendel (www.gregorquendel.com), licença CC-BY 4.0: https://opengameart.org/content/free-crowd-cheering-sounds. Foram usados trechos das faixas "10 - Ambience" e "04 - Strong cheering - II - Short".
