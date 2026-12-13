#pragma once
#include "Arduino.h"
// 20x4 character grid; main.cpp dumps it to a file so a test can read the "LCD".
struct LiquidCrystal_I2C {
  char cell[4][20];
  int col = 0, row = 0;
  LiquidCrystal_I2C(int, int, int) { clear(); }
  void init() {}
  void backlight() {}
  void clear() { for (auto& r : cell) for (char& c : r) c = ' '; }
  void setCursor(int c, int r) { col = c; row = r; }
  void print(char c) { if (col >= 0 && col < 20 && row >= 0 && row < 4) cell[row][col] = c; ++col; }
  void print(const char* t) { for (; *t; ++t) print(*t); }
};
