// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <charconv>
#include <cstdint>
#include <string>
#include <string_view>

// Leitura de arquivos pequenos de /proc e /sys sem alocar a cada chamada: o mesmo buffer é
// reaproveitado. Os caminhos-base podem ser trocados para os testes usarem uma árvore falsa.
struct Roots
{
    std::string proc = "/proc";
    std::string sys = "/sys";
    std::string run = "/run";
};

class Reader
{
public:
    // Lê o arquivo inteiro. dirfd: pasta de referência (AT_FDCWD para caminhos completos)
    bool read(int dirfd, const char *path);
    bool read(const std::string &path);
    // Relê desde o início um arquivo que continua aberto
    bool readFd(int fd);
    std::string_view text() const { return {m_data.data(), m_size}; }

private:
    std::string m_data;
    size_t m_size = 0;
};

// Arquivo de /proc lido a cada segundo: fica aberto entre uma leitura e outra
class OpenFile
{
public:
    OpenFile() = default;
    ~OpenFile();
    OpenFile(const OpenFile &) = delete;
    OpenFile &operator=(const OpenFile &) = delete;
    bool read(const std::string &path, Reader &reader);

private:
    int m_fd = -1;
};

// Corta e devolve a próxima linha / a próxima palavra
std::string_view nextLine(std::string_view &text);
std::string_view nextWord(std::string_view &text);
std::string_view trimmed(std::string_view text);

template<typename T>
bool toNumber(std::string_view word, T &out, int base = 10)
{
    const auto r = std::from_chars(word.data(), word.data() + word.size(), out, base);
    return r.ec == std::errc() && r.ptr != word.data();
}

// Arquivos de uma linha só (sysfs). Vazio ou -1 quando não existe ou não pode ser lido
std::string readLine(const std::string &path);
int64_t readNumber(const std::string &path, int64_t missing = -1);

int64_t monotonicMs();
