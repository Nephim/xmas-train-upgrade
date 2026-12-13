#pragma once

// Switched supply inferred from a 1:1 divider. This is not a wiring verdict.
enum class Reading { Low = 1, Plausible = 2, Investigate = 4 };

inline Reading classify(int minMv, int maxMv, bool error, unsigned highPins) {
  if (error || highPins || minMv < 0 || maxMv < minMv || maxMv - minMv > 100)
    return Reading::Investigate;
  if (maxMv <= 100)
    return Reading::Low;
  if (minMv >= 1750 && maxMv <= 2125)
    return Reading::Plausible;
  return Reading::Investigate;
}
