# TLOU Android · investigação de CPU sobre #51 e R12

Em 15/12/2026, as metas de ganho real continuavam sem confirmação. A branch experimental parte de `a421cb1`. O código ativo do candidato permanece intacto. Os arquivos .patch são experimentos isolados. Não combinar as variantes. Os workflows não produzem APK nem driver.

## Referência no Adreno 750

O script de calibração do pacote reproduziu integralmente os dois arquivos da referência. SHA-256 de matched.json `f3b3254f171b26cbe9ec1c82077f84c91eae66f2597670dabf582f328daa7a10`. SHA-256 de windows.csv `c456d790107528ea04a497086e3aeeba27d3f428be6ce79670ea186f92720a45`.

| Cenário | #51 + R12 em ms | Meta em ms | Chamadas SRT aproximadas por quadro |
|---|---:|---:|---:|
| Pesado direto | 26,109593 | 25,109593 | 4.925 |
| Leve paralelo | 14,781649 | 14,191649 | 2.622 |
| Leve, segunda janela de 55,2 MiB | 15,105740 | 14,515740 | — |

As duas janelas leves tiveram 107,2 e 55,2 MiB em uploads. Para validar ganho, repetir cena, versão, clocks, estado térmico e caches. Separar o modo direto do paralelo. Aguardar o fim das compilações. Medir o intervalo entre flips, sem somar CPU dos workers, tempos de espera, serviço do gravador ou idle-readbacks a no-submissions.

Nas janelas vizinhas do gravador, o ponto de espera principal do pesado foi a fence EOP em liverpool.cpp:1079, com 923 chamadas, 206,23 ms totais e 0,22 ms de publicação. No leve foi WRITE_DATA em liverpool.cpp:1377, com 565 chamadas, 111,24 ms totais e 0,23 ms de publicação. A maior parte da espera ocorreu depois da publicação. As janelas do gravador são independentes das janelas de flips e não identificam a parcela recuperável.

## Resultados experimentais

O arquivo [results.txt](results.txt) preserva os resumos dos jobs. Cada linha começa pelo ID da execução e do job. A unidade de mix-ms é ms por sequência sintética de CPU. Os modos são 0 para o modelo da #51, 1 para o SRT preservado, 2 para SRT com o memo exato ligado, 3 e 4 para o experimento com o memo desligado e ligado, respectivamente. O memo permanece opt-in por GOW3_GPU_DIRTY_MEMO=1.

Os campos de mix-ms são perfil (0 pesado, 1 leve), quantidade de operações de página, modo A, modo B, mediana de A menos B, quantidade de cenários positivos dentre 16 e menor delta. Em reuse o segundo campo distingue a distribuição dispersa (0) da concentrada (1). O teste descarta a rodada inicial e usa dez diferenças pareadas por cenário. O modelo usa o corpo do RangeSet, os helpers SRT, o memo e tabelas geradas. As distribuições de ponteiros e escritas são hipóteses. Ele não executa os comandos PM4 originais nem o jogo.

| Execução | Observação | Decisão |
|---|---|---|
| [49596175360](https://github.com/erickmendes22/tlou-remastered-android/actions/runs/49596175360) e [49596311400](https://github.com/erickmendes22/tlou-remastered-android/actions/runs/49596311400) | 99.165 casos de página em duas operações. A consulta de um byte regrediu nas duas passagens ARM64. Houve regressões incrementais na carga mista. | Excluir a alteração conjunta de GpuBytesInFlight e FetchOldGpuBytes. |
| [49596896448](https://github.com/erickmendes22/tlou-remastered-android/actions/runs/49596896448) e [49597099535](https://github.com/erickmendes22/tlou-remastered-android/actions/runs/49597099535) | Duas variantes de compartilhamento da VMA. Cada versão passou por 12 mil casos e 4.096 remapeamentos ordenados entre threads. Houve perdas com regiões pequenas. | Excluir ambas. |
| [49597940598](https://github.com/erickmendes22/tlou-remastered-android/actions/runs/49597940598) | O índice real de 512 entradas e 200 mil mutações mostraram piora com o reaproveitamento de um nó. Houve 2 mil comparações do conjunto inteiro. O próprio candidato com memo teve 15/16 cenários favoráveis por perfil na distribuição concentrada frente à #51. | Excluir o reaproveitamento. Manter o memo em teste. |
| [49598153486](https://github.com/erickmendes22/tlou-remastered-android/actions/runs/49598153486) e [49598381832](https://github.com/erickmendes22/tlou-remastered-android/actions/runs/49598381832) | Extração isolada. O segundo teste usou a mesma função SRT compilada em cada par. Com uma extração e memo desligado, melhoraram 12/16 cenários pesados e 15/16 leves. | Preservar apenas como experimento. Não promover. |

No último A/B nativo ARM64, o controle sem extrações mediu 0,018612 e 0,010152 ms sintéticos para o SRT sem memo frente à #51, e 0,108622 e 0,060191 ms com memo. Os valores são do pesado e do leve, nessa ordem. Com o memo ligado houve viés de 0,002319 e 0,002200 ms até entre controles equivalentes. Os casos de 1, 4 e 64 extrações foram testes de sensibilidade. Nenhum log da #51 informou essa frequência. Não converter os ganhos de QEMU ou Linux ARM64 para Snapdragon.

Os campos de page-ns são operação (0 consulta, 1 extração), largura, tempo antigo, tempo novo e diferença em ns. Os de vma-result são largura da região, número de regiões, parâmetro de cópia, mediana da diferença em ns e número de pares positivos dentre 12. A distribuição usa o byte alto do gerador módulo 100 e os parâmetros intermediários não correspondem a percentuais exatos.

## Diagnóstico e reprodução

Os patches window e target_wait são diagnósticos independentes das otimizações. Os workflows os aplicam somente em checkout temporário. O primeiro mede chamadas, escritas de um byte, peças e volume por janela. Cada contador usa troca atômica independente e uma operação pode cruzar duas janelas. O segundo preserva a espera exata e separa apenas o trecho após a publicação em tempo anterior ao callback final, execução desse callback, tempo até o retorno do consumidor e tempo sem correspondência. O trecho anterior pode conter outros comandos e cópias. O trecho final inclui a notificação e o escalonamento. O callback mede tempo de parede. Uma cópia iniciada antes da observação fica sem classificação quando não há registro. Os contadores têm custo próprio e não demonstram ganho.

A partir da raiz do repositório, com os logs descompactados em logs, executar

```bash
D=gow3_pc/tests/coverage51
bash "$D/guards.sh"
python3 "$D/windows.py" heavy 'logs/TLOU-Android-Logs (10)(5)/tlou/runtime.log'
python3 "$D/windows.py" light 'logs/TLOU-Android-Logs (7)(6)/tlou/runtime-previous.log'
```

Para reproduzir os benchmarks, consultar os workflows tlou-51-coverage, tlou-51-fetch, tlou-51-vma e tlou-51-reuse nas revisões de cada execução. Os CSVs ficam nos respectivos artefatos. Os jobs com ubuntu-24.04-arm usam CPU ARM64 Linux. Os jobs x64 de coverage executam QEMU Cortex-A76. Os resultados de ambientes diferentes devem ser interpretados separadamente.

## Verificações

A [suíte no ARM64 Linux](https://github.com/erickmendes22/tlou-remastered-android/actions/runs/49599539782) passou pelos 20 testes do repositório, incluindo espera por 1.200 sequências, readbacks, políticas EOP e ring. Também passou por 19.600 pares de intervalos, 40 mil cópias ordenadas, 20 mil esperas exatas, contadores concorrentes e o teste do leitor de logs. No x86-64, test_target, test_window e test_tlou_host_copy_wait passaram com ThreadSanitizer. A [primeira validação no NDK r29](https://github.com/erickmendes22/tlou-remastered-android/actions/runs/49597394342) compilou os objetos de buffer_cache, vk_rasterizer e driver com os contadores de janela. O teste de página passou com ASan e UBSan na execução 49596311400.

A [segunda validação com o NDK r29](https://github.com/erickmendes22/tlou-remastered-android/actions/runs/49598976008) compilou também vk_scheduler e recompilou os três objetos com ambas as instrumentações. A referência de compilação é o candidato com os patches de diagnóstico apenas. Não há validação gráfica, de consumo térmico ou de FPS em dispositivo. Não há medição de assinatura ou instalação nesta etapa.
