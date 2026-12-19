#pragma once
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include <string.h>
#include <mishmesh/core/SdCard.h>

struct MemCard : mishmesh::SdCard {
  bool inserted = true;
  std::map<std::string, std::vector<uint8_t>> files;
  struct Open {
    std::string path;
    size_t pos;
    bool used;
  } open[2] = {};

  mishmesh::SdState state() const override { return inserted ? mishmesh::SdState::Ready : mishmesh::SdState::NoCard; }
  bool mount() override { return inserted; }
  uint64_t totalBytes() override { return 1 << 20; }
  uint64_t usedBytes() override { return 0; }
  bool exists(const char* p) override { return files.count(p) > 0; }
  bool mkdir(const char*) override { return true; }
  int slot(const char* p) {
    for (int i = 0; i < 2; i++)
      if (!open[i].used) {
        open[i] = {p, 0, true};
        return i;
      }
    return -1;
  }
  int openRead(const char* p) override { return exists(p) ? slot(p) : -1; }
  int openWrite(const char* p) override {
    files[p].clear();
    return slot(p);
  }
  int32_t size(int f) override { return (int32_t)files[open[f].path].size(); }
  int read(int f, void* dst, int n) override {
    auto& d = files[open[f].path];
    int k = (int)std::min<size_t>(n, d.size() - open[f].pos);
    memcpy(dst, d.data() + open[f].pos, k);
    open[f].pos += k;
    return k;
  }
  int write(int f, const void* src, int n) override {
    auto& d = files[open[f].path];
    d.insert(d.end(), (const uint8_t*)src, (const uint8_t*)src + n);
    return n;
  }
  void close(int f) override { open[f].used = false; }
  bool rename(const char* a, const char* b) override {
    files[b] = files[a];
    files.erase(a);
    return true;
  }
  bool remove(const char* p) override { return files.erase(p) > 0; }
};
