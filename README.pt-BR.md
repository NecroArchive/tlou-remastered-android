# The Last of Us Remastered Android

Adaptação do **The Last of Us Remastered de PS4 para Android**, baseada no
[port de PC de ravencaio](https://github.com/ravencaio/tlou-remastered-pc), com
runtime Bionic ARM64, compilação nativa da CPU ARM64 (AOT) e renderização Vulkan.

**Versão 0.3.0 · Port Android ARM64 nativo**

[English](README.md) · [Notas da versão](RELEASE_NOTES.md) ·
[Releases](https://github.com/erickmendes22/tlou-remastered-android/releases) · [Código Android](https://github.com/erickmendes22/tlou-remastered-android/tree/release/tlou-daedalus-030) ·
[YouTube — @daedalusemulator](https://www.youtube.com/@daedalusemulator)

## Novidades da 0.3.0

Escolha ZeroFG desligado (padrão), 2×, 3× ou 4× em **Vídeo**, inclusive durante o jogo. Com a geração desligada, o HUD mostra os FPS reais. Quando o Android confirma quadros gerados, o HUD mostra FPS reais e exibidos, por exemplo `30->90`. A apresentação em ordem pode limitar os FPS reais conforme a taxa da tela. A partir de 720p, apenas os quadros gerados usam uma grade de 540p e podem perder nitidez. A geração exige trabalho adicional da GPU e pode aumentar a latência.

- FSR 1 com RCAS experimental, inversão de vermelho e azul e download de drivers Turnip. O APK inclui e seleciona automaticamente o PanVK experimental em Mali CSF compatível no Android 15 ou superior.
- Controles equilibrados com L1 reposicionado, seletor de itens simplificado, volume de 100% a 300% com limitador de picos e traduções revisadas.
- Otimizações de comandos, cópias e leituras da GPU, correção de vídeos acelerados e de falhas de pilha ARM64 e recuperação de falhas de memória esparsa Vulkan.

## Recursos

- Launcher e ícone com tema de The Last of Us; preparação automática no celular.
- Instalação por PKG ou seleção de uma pasta de jogo já extraída.
- Controles na tela e suporte a controle físico.
- Menu durante o jogo pelo gesto da borda esquerda para a direita.
- Modos de tela cheia ajustáveis durante o gameplay.
- HUD de FPS/GPU/CPU em uma linha, com posição e visibilidade configuráveis.
- Resolução original e patches de 720p, 540p e 360p; patches opcionais para SSAO,
  motion blur, profundidade de campo, bloom, sombras solares e subsurface.
- Limites de 30, 60 ou 120 FPS e configuração de VSync. O limite selecionado não
  significa que todas as cenas ou aparelhos atingirão essa taxa.
- Drivers Vulkan incluídos e importação de drivers ZIP ou SO.
- Importação/exportação de saves em ZIP; seletor de saves com metadados reais
  dos slots e miniaturas quando fornecidas pelo jogo.
- Interface em português brasileiro, inglês, espanhol, francês, alemão,
  italiano, turco, polonês, russo e hindi. O idioma padrão segue o sistema,
  com fallback para inglês. O idioma do jogo é escolhido dentro dele.
- Visualização e exportação de logs em ZIP.

As configurações de desempenho selecionadas nos testes ficam aplicadas
internamente. Os controles experimentais de medição foram retirados da interface.

## Requisitos e versão do jogo

- **Android 11 ou superior**, com ambiente Android ARM de 64 bits e suporte a Vulkan.
- Uma cópia própria do jogo de PS4, **atualizada para 01.11**. A versão **01.00
  não é suportada para jogar nem para compilar a CPU ARM64**. O aplicativo orienta
  a atualizar para 01.11. A pasta 01.00 ainda pode receber a migração automática
  de um update 01.11 válido; os patches são selecionados pelo SHA-256 verificado.
- O título de referência é **CUSA00552**; IDs regionais como CUSA00556
  exigem um executável conhecido. O CUSA sozinho não garante os patches.
- Espaço para o jogo extraído. A instalação por PKG precisa de espaço para a
  extração enquanto o pacote original ainda está armazenado.

Os testes no Android incluem Redmagic 10 Pro e 11 Pro. O desempenho varia
conforme aparelho, cena e configuração. Os benchmarks de PC não se aplicam
diretamente ao Android.

| Família da GPU | Driver incluído por padrão |
| --- | --- |
| Adreno 7xx / 8xx | Turnip Gen 41 Performance |
| Adreno 6xx | Turnip 27.0.0 R2 |

É possível selecionar ou importar outro driver nos ajustes. Essa seleção
padrão não confirma compatibilidade com todos os modelos dessas famílias.

## Como instalar

1. Instale o APK distribuído pelo projeto. Para atualizar uma build compatível,
   instale por cima da anterior, preservando os dados e saves.
2. Conceda o acesso a arquivos solicitado e selecione a pasta extraída do jogo
   ou use a instalação por PKG no launcher.
3. Se o jogo estiver em 01.00, instale o update 01.11. O aplicativo pode
   migrar automaticamente uma atualização 01.11 válida já existente. Depois,
   conclua a preparação, compile a CPU ARM64 e toque em **Jogar**.
4. Ajuste resolução, patches e controles. Durante o jogo, deslize da borda
   esquerda para a direita para abrir o menu.

Exporte os saves antes de desinstalar o aplicativo ou limpar os dados dele.

## Estado da versão 0.3.0

Testes do port em Adreno 750, 830 e 840. ZeroFG ainda requer validação em aparelho.

- A compilação de shaders pode causar pausas, principalmente ao entrar em uma
  área pela primeira vez.
- A sincronização seletiva dos resultados de física trata a deformação
  relatada dos personagens mantendo **Readback 1**. Esta build não usa Readback 2.
- A proteção do processamento de colisões estáticas evita o acesso ao submesh
  inválido identificado no crash. Ela mantém os resultados válidos e descarta
  apenas o inválido. A proteção passou nos testes automatizados; falta confirmar
  o mesmo trecho no aparelho que apresentou a falha.
- Ainda podem existir problemas gráficos, de colisão ou de estabilidade em cenas específicas.

Ao relatar um problema, use **Sobre → Exportar logs ZIP**, informe a cena,
passos, aparelho, GPU, driver, versão do jogo e configurações. Indique se a falha
está na execução atual ou na anterior do ZIP.
[Relatar problema](https://github.com/erickmendes22/tlou-remastered-android/issues).

## Desenvolvimento, créditos e licença

- [ZeroFG 1.3.0](https://github.com/ZeroFGLabs/ZeroFG/tree/f96473f90a7ba2e74ec79ab7419fe55b6d248c68) © 2026 hy300leosquizz and the ZeroFG contributors · GPL-2.0-or-later · correção de sincronização de buffer e integração Vulkan por Erick Mendes.
- [StevenMXZ](https://github.com/StevenMXZ/Adreno-Tools-Drivers) · Mesa Turnip / [Turnip Gen 41 Performance](https://github.com/erickmendes22/WinlatorComponents/tree/turnip-v41-a7xx) · erickmendes22.
- [MineGraph](https://github.com/MineGraph-bilibili/panvk-Android) · Mesa PanVK / [God of War III Android](https://github.com/erickmendes22/gow3_android_daedalus_fork) · Mali, R/B.
- AMD FidelityFX Super Resolution 1 / RCAS · shadPS4 Vulkan · Bloodborne-Android (AHardwareBuffer) · [inFAMOUS Second Son Android](https://github.com/erickmendes22/iss_android) (HUD).


O código Android e o fluxo de build estão na
[árvore de fontes Android](https://github.com/erickmendes22/tlou-remastered-android/tree/release/tlou-daedalus-030). Consulte o [guia de build](android/README.md).
Alterações apenas na documentação não exigem gerar outro APK.

Adaptação Android: **Erick Mendes / Daedalus Emulator**. Referência de PC:
**ravencaio/tlou-remastered-pc**. Tradução de CPU: **FEX-Emu**. Drivers:
**Mesa/Turnip e libadrenotools**. A base também inclui contribuições de
BilalReloaded / bc160201983, FelipePrado0 / SpartanPort, SuperMedo, HayatoG e
shadPS4. Os demais componentes preservam suas próprias licenças. Os créditos
detalhados herdados estão na [documentação histórica de PC](docs/PC_PORT_REFERENCE.md).

Código sob **GPL-2.0-or-later**; consulte [LICENSE](LICENSE). Nenhum arquivo do
jogo é distribuído no repositório ou APK. Projeto não oficial, sem vínculo com
Sony Interactive Entertainment ou Naughty Dog.
