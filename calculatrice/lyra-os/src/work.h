// Lyra : mémoire de travail partagée par les applications (une seule tourne à la fois).
#ifndef LYRA_WORK_H
#define LYRA_WORK_H

#define WORK_SIZE 12000
extern union work_u {
  char c[WORK_SIZE];
  double d[WORK_SIZE / sizeof(double)];
} g_work;

#endif
