#include "../main/reading.h"
#include <cassert>
#include <initializer_list>
int main() {
  assert(classify(0, 100, false, 0) == Reading::Low);
  assert(classify(101, 101, false, 0) == Reading::Investigate);
  assert(classify(1749, 1750, false, 0) == Reading::Investigate);
  assert(classify(1750, 1850, false, 0) == Reading::Plausible);
  assert(classify(2100, 2125, false, 0) == Reading::Plausible);
  assert(classify(2100, 2126, false, 0) == Reading::Investigate);
  assert(classify(1800, 1901, false, 0) == Reading::Investigate);
  assert(classify(1900, 1900, true, 0) == Reading::Investigate);
  for (int pin : {2, 4, 5, 6, 7})
    assert(classify(1900, 1900, false, 1u << pin) == Reading::Investigate);
}
