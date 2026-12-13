/** @file LittleFS.h @brief Back the filesystem-dependent host tests with temporary local files. */
#pragma once
#include <fstream>
#include <filesystem>
#include <string>
#include <utility>
#include <stdint.h>

class File {
  public:
    File() = default;

    explicit File(const std::string& path, const char* mode = "r")
        : in(path, std::ios::binary | (mode[0] == 'a' ? std::ios::out | std::ios::app : std::ios::in)),
          path(path) {
    }

    explicit operator bool() const {
        return in.is_open();
    }

    size_t size() {
        return in.is_open() ? std::filesystem::file_size(path) : 0;
    }

    int available() {
        return in.is_open() && in.peek() != EOF;
    }

    int read() {
        return in.get();
    }

    size_t read(uint8_t* dest, size_t n) {
        in.read(reinterpret_cast<char*>(dest), n);

        return static_cast<size_t>(in.gcount());
    }

    size_t readBytes(char* dest, size_t n) {
        in.read(dest, n);

        return static_cast<size_t>(in.gcount());
    }

    size_t readBytes(uint8_t* dest, size_t n) {
        return readBytes(reinterpret_cast<char*>(dest), n);
    }

    bool seek(size_t at) {
        in.clear();
        in.seekg(at);

        return !in.fail();
    }

    size_t write(const uint8_t* src, size_t n) {
        in.write(reinterpret_cast<const char*>(src), n);

        return in ? n : 0;
    }

    size_t write(uint8_t value) {
        in.put(char(value));

        return in ? 1 : 0;
    }

    void flush() {
        in.flush();
    }

    void close() {
        in.close();
    }

  private:
    std::fstream in;
    std::string path;
};

class LittleFSShim {
  public:
    explicit LittleFSShim(std::string root = "") : root(std::move(root)) {
    }

    void setRoot(const std::string& path) {
        root = path;
    }

    bool begin(bool) {
        return true;
    }

    File open(const char* path, const char* mode) {
        return File(root + path, mode);
    }

    bool exists(const char* path) {
        return std::filesystem::exists(root + path);
    }

    bool mkdir(const char* path) {
        return std::filesystem::create_directories(root + path);
    }

    bool remove(const char* path) {
        return std::filesystem::remove(root + path);
    }

    size_t totalBytes() {
        return 0x160000;
    }

    size_t usedBytes() {
        size_t total = 0;

        for (auto& file : std::filesystem::recursive_directory_iterator(root))
            if (file.is_regular_file())
                total += file.file_size();
        return total;
    }

  private:
    std::string root;
};

extern LittleFSShim LittleFS;
