# Pulse

Monitor de sistema nativo do **Perspicio OS** (versão 0.1.1), feito para gastar o mínimo.
C++17, Qt 6, QML e Perspicio UI. Licença MIT.

![Visão geral](docs/imagens/visao-geral.png)

## Instalar no Perspicio OS (Debian 13)

Precisa do Perspicio UI (`qml6-module-perspicio-ui`), já usado pelos outros aplicativos.

```sh
./build-deb.sh                          # instala o necessário para compilar e gera o .deb
sudo apt install ../pulse_0.1.1_amd64.deb
```

Só compilar e testar: `./build.sh` (abre com `./build.sh --run`). O Monitor do Sistema do KDE não é
alterado.

## Usar

- **Processos:** clique no título de uma coluna para ordenar; selecione e use **Encerrar…**, ou o
  botão direito para forçar. Só é possível encerrar processos seus.
- **Menu ⋯:** intervalo, medida de memória, agrupamento por aplicativo, tarefas do kernel, tema e desfoque.
- **Teclado:** Ctrl+1 a Ctrl+5 seções, Ctrl+F pesquisar, Delete encerrar, Shift+Delete forçar, Ctrl+Q sair.

## Como ler os números

- **CPU de um processo:** porcentagem do processador inteiro. Num computador de 8 núcleos lógicos,
  um processo que ocupa um deles aparece com 12,5%.
- **RSS** conta inteiras as partes que vários processos dividem; **PSS** as reparte; **USS** conta só o
  que é exclusivo. PSS e USS de processos de outros usuários aparecem como “—”: o sistema não permite ler.
- **Disco e rede:** só dispositivos físicos, para nada ser contado duas vezes.
- **Placa de vídeo Intel:** o sistema só informa por quanto tempo ela ficou em repouso. O valor é o
  tempo restante, uma estimativa. Placas AMD informam o uso real.

Preferências: `~/.config/Perspicio/Pulse.conf`. Sem telemetria e sem internet.

Medições e limitações: [docs/RELATORIO.md](docs/RELATORIO.md). Para medir no seu computador: `tests/bench.sh`.
