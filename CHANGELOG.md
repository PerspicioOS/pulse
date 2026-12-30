# Changelog

## 0.1.3 — 2026-12-30

- `pulse --process <PID>` abre em Processos com o processo selecionado. O `.desktop` declara `X-Perspicio-ShowProcess=true`, para outros aplicativos saberem que podem pedir.

## 0.1.2 — 2026-12-29

- Inclui os metadados AppStream: descrição e recursos aparecem na PStore. Sem mudanças no aplicativo.

## 0.1.1 — 2026-12-23

- Automated Debian builds and cryptographically verified build provenance.

## 0.1.0 — 21/12/2026

Primeira versão.

- Visão geral, Processos, Desempenho, Armazenamento e Sistema.
- Leitura direta de `/proc` e `/sys` em thread auxiliar, só do que a seção aberta mostra; parada
  total quando a janela está minimizada ou fora da vista.
- Memória em RSS, PSS ou USS; agrupamento por aplicativo.
- Encerramento com confirmação, protegido contra reutilização de PID.
- `.desktop`, ícone, `--help` e `--version`.
