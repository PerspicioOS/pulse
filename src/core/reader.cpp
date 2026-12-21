// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "reader.h"

#include <cerrno>
#include <ctime>
#include <fcntl.h>
#include <unistd.h>

bool Reader::readFd(int fd)
{
    m_size = 0;
    if (m_data.size() < 4096)
        m_data.resize(4096);
    for (;;) {
        const ssize_t n = ::pread(fd, m_data.data() + m_size, m_data.size() - m_size, off_t(m_size));
        if (n < 0) {
            if (errno == EINTR)
                continue;
            m_size = 0;
            return false;
        }
        if (n == 0)
            return m_size > 0;
        m_size += size_t(n);
        if (m_size == m_data.size())
            m_data.resize(m_data.size() * 2);
    }
}

bool Reader::read(int dirfd, const char *path)
{
    m_size = 0;
    const int fd = ::openat(dirfd, path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return false;
    const bool ok = readFd(fd);
    ::close(fd);
    return ok;
}

bool Reader::read(const std::string &path) { return read(AT_FDCWD, path.c_str()); }

OpenFile::~OpenFile()
{
    if (m_fd >= 0)
        ::close(m_fd);
}

bool OpenFile::read(const std::string &path, Reader &reader)
{
    if (m_fd < 0)
        m_fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    return m_fd >= 0 && reader.readFd(m_fd);
}

std::string_view nextLine(std::string_view &text)
{
    const size_t end = text.find('\n');
    const std::string_view line = text.substr(0, end);
    text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    return line;
}

std::string_view nextWord(std::string_view &text)
{
    size_t i = 0;
    while (i < text.size() && (text[i] == ' ' || text[i] == '\t'))
        ++i;
    size_t end = i;
    while (end < text.size() && text[end] != ' ' && text[end] != '\t' && text[end] != '\n')
        ++end;
    const std::string_view word = text.substr(i, end - i);
    text.remove_prefix(end);
    return word;
}

std::string_view trimmed(std::string_view t)
{
    const auto space = [](char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\0'; };
    while (!t.empty() && space(t.front()))
        t.remove_prefix(1);
    while (!t.empty() && space(t.back()))
        t.remove_suffix(1);
    return t;
}

std::string readLine(const std::string &path)
{
    Reader r;
    if (!r.read(path))
        return {};
    std::string_view text = r.text();
    return std::string(trimmed(nextLine(text)));
}

int64_t readNumber(const std::string &path, int64_t missing)
{
    int64_t value = 0;
    return toNumber(readLine(path), value) ? value : missing;
}

int64_t monotonicMs()
{
    timespec t{};
    ::clock_gettime(CLOCK_MONOTONIC, &t);
    return int64_t(t.tv_sec) * 1000 + t.tv_nsec / 1000000;
}
