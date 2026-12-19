// Fonctions spéciales et lois de probabilité.
const LANCZOS = [
  0.99999999999980993, 676.5203681218851, -1259.1392167224028, 771.32342877765313,
  -176.61502916214059, 12.507343278686905, -0.13857109526572012, 9.9843695780195716e-6, 1.5056327351493116e-7,
]
export function lgamma(x: number): number {
  if (x < 0.5) return Math.log(Math.PI / Math.abs(Math.sin(Math.PI * x))) - lgamma(1 - x)
  x -= 1
  let a = LANCZOS[0]
  const t = x + 7.5
  for (let i = 1; i < 9; i++) a += LANCZOS[i] / (x + i)
  return 0.5 * Math.log(2 * Math.PI) + (x + 0.5) * Math.log(t) - t + Math.log(a)
}
export function gamma(x: number): number {
  if (Number.isInteger(x)) {
    if (x <= 0) return NaN
    if (x <= 171) { let r = 1; for (let i = 2; i < x; i++) r *= i; return r }
    return Infinity
  }
  if (x < 0.5) return Math.PI / (Math.sin(Math.PI * x) * gamma(1 - x))
  if (x > 171.6) return Infinity
  x -= 1
  let a = LANCZOS[0]
  const t = x + 7.5
  for (let i = 1; i < 9; i++) a += LANCZOS[i] / (x + i)
  return Math.sqrt(2 * Math.PI) * Math.pow(t, x + 0.5) * Math.exp(-t) * a
}
export function lbinom(n: number, k: number) { return lgamma(n + 1) - lgamma(k + 1) - lgamma(n - k + 1) }

export function erf(x: number): number {
  // série / fraction continue via erfc pour une bonne précision
  const s = Math.sign(x), a = Math.abs(x)
  if (a < 3) {
    let sum = a, term = a
    for (let n = 1; n < 200; n++) {
      term *= -a * a / n
      const add = term / (2 * n + 1)
      sum += add
      if (Math.abs(add) < 1e-17 * Math.abs(sum)) break
    }
    return s * (2 / Math.sqrt(Math.PI)) * sum
  }
  return s * (1 - erfc(a))
}
export function erfc(x: number): number {
  if (x < 3) return 1 - erf(x)
  // fraction continue de Lentz
  let f = x, C = x, D = 0
  for (let n = 1; n < 300; n++) {
    const an = n / 2
    D = x + an * D; D = D === 0 ? 1e-300 : 1 / D
    C = x + an / C; if (C === 0) C = 1e-300
    const delta = C * D
    f *= delta
    if (Math.abs(delta - 1) < 1e-16) break
  }
  return Math.exp(-x * x) / (f * Math.sqrt(Math.PI))
}

// Gamma incomplète régularisée P(a, x)
export function gammaP(a: number, x: number): number {
  if (x <= 0) return 0
  if (x < a + 1) {
    let sum = 1 / a, del = sum, ap = a
    for (let n = 0; n < 1000; n++) { ap += 1; del *= x / ap; sum += del; if (Math.abs(del) < Math.abs(sum) * 1e-16) break }
    return sum * Math.exp(-x + a * Math.log(x) - lgamma(a))
  }
  return 1 - gammaQcf(a, x)
}
function gammaQcf(a: number, x: number) {
  let b = x + 1 - a, c = 1e300, d = 1 / b, h = d
  for (let i = 1; i < 1000; i++) {
    const an = -i * (i - a)
    b += 2
    d = an * d + b; if (Math.abs(d) < 1e-300) d = 1e-300
    c = b + an / c; if (Math.abs(c) < 1e-300) c = 1e-300
    d = 1 / d
    const del = d * c
    h *= del
    if (Math.abs(del - 1) < 1e-16) break
  }
  return Math.exp(-x + a * Math.log(x) - lgamma(a)) * h
}

// Bêta incomplète régularisée I_x(a, b)
export function betaI(x: number, a: number, b: number): number {
  if (x <= 0) return 0
  if (x >= 1) return 1
  const bt = Math.exp(lgamma(a + b) - lgamma(a) - lgamma(b) + a * Math.log(x) + b * Math.log(1 - x))
  if (x < (a + 1) / (a + b + 2)) return bt * betacf(x, a, b) / a
  return 1 - bt * betacf(1 - x, b, a) / b
}
function betacf(x: number, a: number, b: number) {
  const qab = a + b, qap = a + 1, qam = a - 1
  let c = 1, d = 1 - qab * x / qap
  if (Math.abs(d) < 1e-300) d = 1e-300
  d = 1 / d
  let h = d
  for (let m = 1; m <= 1000; m++) {
    const m2 = 2 * m
    let aa = m * (b - m) * x / ((qam + m2) * (a + m2))
    d = 1 + aa * d; if (Math.abs(d) < 1e-300) d = 1e-300
    c = 1 + aa / c; if (Math.abs(c) < 1e-300) c = 1e-300
    d = 1 / d; h *= d * c
    aa = -(a + m) * (qab + m) * x / ((a + m2) * (qap + m2))
    d = 1 + aa * d; if (Math.abs(d) < 1e-300) d = 1e-300
    c = 1 + aa / c; if (Math.abs(c) < 1e-300) c = 1e-300
    d = 1 / d
    const del = d * c
    h *= del
    if (Math.abs(del - 1) < 1e-16) break
  }
  return h
}

// Inversion numérique d'une fonction de répartition croissante
export function invert(cdf: (x: number) => number, p: number, lo: number, hi: number): number {
  // élargit l'intervalle si nécessaire
  for (let i = 0; i < 200 && cdf(lo) > p; i++) lo = lo - Math.max(1, Math.abs(lo))
  for (let i = 0; i < 200 && cdf(hi) < p; i++) hi = hi + Math.max(1, Math.abs(hi))
  for (let i = 0; i < 200; i++) {
    const mid = (lo + hi) / 2
    if (cdf(mid) < p) lo = mid; else hi = mid
    if (hi - lo <= 1e-15 * Math.max(1, Math.abs(mid))) break
  }
  return (lo + hi) / 2
}

export const normPdf = (x: number, m = 0, s = 1) => Math.exp(-0.5 * ((x - m) / s) ** 2) / (s * Math.sqrt(2 * Math.PI))
export const normCdf = (x: number, m = 0, s = 1) => {
  const z = (x - m) / (s * Math.SQRT2)
  return z < 0 ? 0.5 * erfc(-z) : 1 - 0.5 * erfc(z)
}
export function invNorm(p: number, m = 0, s = 1): number {
  if (p <= 0) return -Infinity
  if (p >= 1) return Infinity
  // Acklam + raffinement de Newton
  const a = [-3.969683028665376e1, 2.209460984245205e2, -2.759285104469687e2, 1.38357751867269e2, -3.066479806614716e1, 2.506628277459239]
  const b = [-5.447609879822406e1, 1.615858368580409e2, -1.556989798598866e2, 6.680131188771972e1, -1.328068155288572e1]
  const c = [-7.784894002430293e-3, -3.223964580411365e-1, -2.400758277161838, -2.549732539343734, 4.374664141464968, 2.938163982698783]
  const d = [7.784695709041462e-3, 3.224671290700398e-1, 2.445134137142996, 3.754408661907416]
  const pl = 0.02425
  let x: number
  if (p < pl) { const q = Math.sqrt(-2 * Math.log(p)); x = (((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) / ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1) }
  else if (p <= 1 - pl) { const q = p - 0.5, r = q * q; x = (((((a[0] * r + a[1]) * r + a[2]) * r + a[3]) * r + a[4]) * r + a[5]) * q / (((((b[0] * r + b[1]) * r + b[2]) * r + b[3]) * r + b[4]) * r + 1) }
  else { const q = Math.sqrt(-2 * Math.log(1 - p)); x = -(((((c[0] * q + c[1]) * q + c[2]) * q + c[3]) * q + c[4]) * q + c[5]) / ((((d[0] * q + d[1]) * q + d[2]) * q + d[3]) * q + 1) }
  for (let i = 0; i < 2; i++) { const e = normCdf(x) - p; x -= e / normPdf(x) }
  return m + s * x
}

export const studentCdf = (t: number, k: number) => {
  const x = k / (k + t * t)
  const tail = 0.5 * betaI(x, k / 2, 0.5)
  return t >= 0 ? 1 - tail : tail
}
export const studentPdf = (t: number, k: number) => Math.exp(lgamma((k + 1) / 2) - lgamma(k / 2) - 0.5 * Math.log(k * Math.PI) - (k + 1) / 2 * Math.log(1 + t * t / k))
export const chi2Cdf = (x: number, k: number) => (x <= 0 ? 0 : gammaP(k / 2, x / 2))
export const chi2Pdf = (x: number, k: number) => {
  if (x < 0) return 0
  if (x === 0) return k === 2 ? 0.5 : k < 2 ? Infinity : 0
  return Math.exp((k / 2 - 1) * Math.log(x) - x / 2 - (k / 2) * Math.LN2 - lgamma(k / 2))
}
export const fisherCdf = (x: number, d1: number, d2: number) => (x <= 0 ? 0 : betaI(d1 * x / (d1 * x + d2), d1 / 2, d2 / 2))
export const fisherPdf = (x: number, d1: number, d2: number) => {
  if (x < 0) return 0
  if (x === 0) return d1 === 2 ? 1 : d1 < 2 ? Infinity : 0
  return Math.exp(0.5 * (d1 * Math.log(d1 * x) + d2 * Math.log(d2) - (d1 + d2) * Math.log(d1 * x + d2)) - Math.log(x) - (lgamma(d1 / 2) + lgamma(d2 / 2) - lgamma((d1 + d2) / 2)))
}

export const binomPdf = (k: number, n: number, p: number) => {
  if (k < 0 || k > n || !Number.isInteger(k)) return 0
  if (p === 0) return k === 0 ? 1 : 0
  if (p === 1) return k === n ? 1 : 0
  return Math.exp(lbinom(n, k) + k * Math.log(p) + (n - k) * Math.log(1 - p))
}
export const binomCdf = (k: number, n: number, p: number) => {
  k = Math.floor(k)
  if (k < 0) return 0
  if (k >= n) return 1
  return 1 - betaI(p, k + 1, n - k)
}
export const poissonPdf = (k: number, l: number) => (k < 0 || !Number.isInteger(k) ? 0 : Math.exp(k * Math.log(l) - l - lgamma(k + 1)))
export const poissonCdf = (k: number, l: number) => (k < 0 ? 0 : 1 - gammaP(Math.floor(k) + 1, l))
export const geomPdf = (k: number, p: number) => (k < 1 || !Number.isInteger(k) ? 0 : Math.pow(1 - p, k - 1) * p)
export const geomCdf = (k: number, p: number) => (k < 1 ? 0 : 1 - Math.pow(1 - p, Math.floor(k)))
export const hyperPdf = (k: number, N: number, K: number, n: number) => {
  if (!Number.isInteger(k) || k < Math.max(0, n - (N - K)) || k > Math.min(n, K)) return 0
  return Math.exp(lbinom(K, k) + lbinom(N - K, n - k) - lbinom(N, n))
}
export function hyperCdf(k: number, N: number, K: number, n: number) {
  let s = 0
  for (let i = Math.max(0, n - (N - K)); i <= Math.min(Math.floor(k), n, K); i++) s += hyperPdf(i, N, K, n)
  return Math.min(1, s)
}

// Plus petite valeur entière k telle que P(X ≤ k) ≥ p
export function invDiscrete(cdf: (k: number) => number, p: number, lo: number, hi: number): number {
  if (p <= cdf(lo)) return lo
  let a = lo, b = hi
  for (let i = 0; i < 80 && cdf(b) < p - 1e-15; i++) b = b * 2 + 1
  while (b - a > 1) {
    const m = Math.floor((a + b) / 2)
    if (cdf(m) >= p - 1e-15) b = m; else a = m
  }
  return b
}

export function erfinvApprox(y: number) { return invNorm((y + 1) / 2) / Math.SQRT2 }
