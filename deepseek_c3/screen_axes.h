#pragma once

// Convert a vector between screen orientations, in clockwise quarter turns.
template<typename T>
inline void rotateScreenAxes(T& x, T& y, int turns) {
  for (int step = 0; step < (turns & 3); ++step) {
    T oldX = x;
    x = y;
    y = -oldX;
  }
}
