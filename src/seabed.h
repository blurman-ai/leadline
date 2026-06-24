#pragma once

namespace leadline
{

// Параметры аналитического дна (ground truth). Все величины в метрах, глубина положительна
// вниз. Детерминировано: одни параметры -> одно поле (CLAUDE.md, determinism).
struct SeabedParams
{
  // Базовый склон: глубина растёт в сторону оффшор (по y).
  double baseDepth = 5.0;   // глубина у y = 0
  double slopePerY = 0.012; // прирост глубины на 1 м по y

  // Канал (thalweg) вдоль изогнутой осевой x = channelX0 + channelAmp*sin(channelWave*y).
  double channelDepth = 9.0; // насколько канал глубже
  double channelSigma = 38.0;
  double channelX0 = 520.0;
  double channelAmp = 120.0;
  double channelWave = 0.0055;

  // Банка (shoal): гауссов холм, дно мельче.
  double bankHeight = 6.5;
  double bankSigma = 70.0;
  double bankX = 300.0;
  double bankY = 660.0;

  // Стена (причал): вертикальный разрыв глубины вдоль линии x = wallX на диапазоне y.
  double wallX = 770.0;
  double wallY0 = 220.0;
  double wallY1 = 510.0;
  double wallStep = 7.0; // высота стены (скачок глубины)
};

// Глубина дна (м, положительная вниз) в мировой точке (x, y).
double seabedDepth(const SeabedParams &p, double x, double y);

} // namespace leadline
