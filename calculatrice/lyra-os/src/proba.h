// Lyra : lois de probabilité (densités, fonctions de répartition, quantiles).
#ifndef LYRA_PROBA_H
#define LYRA_PROBA_H

#include <stdbool.h>

// Fonctions spéciales
double beta_inc(double a, double b, double x);  // bêta incomplète régularisée I_x(a,b)
double gamma_inc(double a, double x);           // gamma incomplète régularisée P(a,x)

// Loi normale N(mu, sigma)
double normal_pdf(double x, double mu, double sigma);
double normal_cdf(double x, double mu, double sigma);
double normal_inv(double p, double mu, double sigma);
// Student à k degrés de liberté
double student_pdf(double t, double k);
double student_cdf(double t, double k);
double student_inv(double p, double k);
// Khi deux à k degrés de liberté
double chi2_pdf(double x, double k);
double chi2_cdf(double x, double k);
// Fisher (d1, d2)
double fisher_pdf(double x, double d1, double d2);
double fisher_cdf(double x, double d1, double d2);

// Lois décrites par un tableau de paramètres (pour l'application Probabilités)
typedef struct {
  const char *name;      // « Binomiale »
  const char *notation;  // « B(n, p) »
  int np;                // nombre de paramètres
  const char *pname[3];
  double pdef[3];
  bool discrete;
} law_t;

enum { L_BINOM, L_NORMAL, L_STUDENT, L_CHI2, L_FISHER, L_POISSON, L_GEOM, L_HYPER, L_EXPO, L_UNIF, L_COUNT };
extern const law_t LAWS[L_COUNT];

// Paramètres valides ? (sinon message d'erreur dans *why)
bool law_check(int law, const double *p, const char **why);
double law_pdf(int law, const double *p, double x);  // densité ou P(X = x)
double law_cdf(int law, const double *p, double x);  // P(X ≤ x)
double law_inv(int law, const double *p, double q);  // plus petit x tel que P(X ≤ x) ≥ q
void law_range(int law, const double *p, double *a, double *b);  // zone à tracer
double law_min(int law, const double *p);                         // plus petite valeur possible
double law_max(int law, const double *p);

#endif
