# Relatório — Pulse 0.1.0

## Ambiente

Não foi um Debian 13. Foi uma máquina virtual com 2 núcleos e sem placa de vídeo, com KWin/Wayland e
Plasma 6.4 reais (Ubuntu 25.10, Qt 6.9.2). A compilação e os testes automáticos também passaram com o
Qt 6.8.4, da mesma série do Debian 13.

## Metas

| Meta | Resultado | |
|---|---|---|
| Abrir em menos de 300 ms | 98 a 260 ms até a primeira imagem, com arquivos já em cache | atingida |
| PSS abaixo de 50 MiB | 31 a 33 MiB com o Plasma aberto | atingida |
| CPU abaixo de 1% de um núcleo | 0 a 0,5%; com 393 processos no sistema, até 0,7%, ou 0,83% em PSS com agrupamento | atingida |
| Pacote instalado abaixo de 2 MiB | 0,8 MiB | atingida |

O PSS depende do que mais está aberto, porque as bibliotecas do Qt e do KDE são divididas entre os
programas. Só com o KWin, sem a área de trabalho, foi de 49 a 52 MiB, e a seção Processos passou da meta.

Minimizado: nenhuma leitura e 0 de CPU em 10 s. Fechado: nenhum processo restante.

## Precisão

| Teste | Esperado | Medido |
|---|---|---|
| Processo ocupando um núcleo de dois | 50,0% | 49,5 a 49,7% |
| 64 MiB próprios + 64 MiB divididos com outro processo: RSS / PSS / USS | ~128 / ~96 / ~64 MiB, mais o programa | 132,6 / 98,4 / 64,2 MiB |

## Processos

- Encerrar pela interface, com confirmação: funcionou.
- Mesmo PID com outro instante de início (PID reutilizado): recusado, processo intacto.
- Processo que ignora o pedido normal: encerrado à força. Processo de outro usuário: negado.
- São 24 testes automáticos, incluindo discos com LUKS, sensores sem resposta e arquivos ausentes.
- Conexões: nenhuma de rede (`strace`); nenhum subprocesso.

## Decisões que valem saber

- **O desenho é feito pelo processador, não pela placa de vídeo.** Carregar o driver de vídeo levava o
  PSS de 52 para mais de 100 MiB (medido só com o KWin). A transparência e o desfoque continuam a cargo do KWin.
- **O sensor `dell_smm` é ignorado.** Em notebooks Dell, lê-lo pode travar o processador por alguns
  milissegundos. A temperatura vem do `coretemp`.
- **Agrupamento só pelo grupo que o Plasma cria para cada aplicativo** (cgroup). O que não tem essa
  identificação fica solto, em vez de ser agrupado por palpite.

## Não testado

- Debian 13, o Dell Latitude 3400, o desfoque do KWin e a primeira abertura depois de ligar o computador.
- Placa de vídeo, temperaturas e LUKS em hardware real: foram testados com arquivos simulados.
- Agrupamento numa sessão real do Plasma: foi testado com grupos criados à mão.

## Limitações

- Placas NVIDIA com driver proprietário aparecem como “Indisponível”: o uso exigiria uma biblioteca da NVIDIA.
- O kernel arredonda o tempo de CPU em centésimos de segundo: com intervalo de 1 s, a precisão por
  processo é de 1% de um núcleo.
- Não encerra processos de outros usuários nem do sistema. Isso pediria senha de administrador.
