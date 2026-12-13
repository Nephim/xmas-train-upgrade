#pragma once
#include <cstdint>
struct Playlist {
  uint8_t mode = 0, count = 0, ids[8]{};
  bool valid(const uint16_t *durations) const {
    if (!count || count > 8 || mode > 2)
      return false;
    unsigned mask = 0;
    for (int i = 0; i < count; ++i) {
      int id = ids[i];
      if (id < 4 || id > 11 || !durations[id - 4] || (mask & (1u << id)))
        return false;
      mask |= 1u << id;
    }
    return true;
  }
  template <class Open> bool next(int previous, bool natural, Open open) const {
    int index = 0;
    while (index < count && ids[index] != previous)
      ++index;
    if (natural && mode == 2 && index < count)
      return open(previous);
    for (int i = 0; i < count; ++i) {
      if (++index >= count) {
        if (natural && !mode)
          break;
        index = 0;
      }
      if (open(ids[index]))
        return true;
    }
    return false;
  }
};
static_assert(sizeof(Playlist) == 10);

inline int fadeMusic(int sample, unsigned position, unsigned total) {
  unsigned gain = position < 800 ? position : 800;
  if (total && position >= total)
    return 0;
  if (total && total - position < gain)
    gain = total - position;
  return sample * int(gain) / 800;
}
