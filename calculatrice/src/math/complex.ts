// Arithmétique complexe en flottants.
export interface Cx { re: number; im: number }
export const C = (re: number, im = 0): Cx => ({ re, im })

export const cadd = (a: Cx, b: Cx) => C(a.re + b.re, a.im + b.im)
export const csub = (a: Cx, b: Cx) => C(a.re - b.re, a.im - b.im)
export const cneg = (a: Cx) => C(-a.re, -a.im)
export function cmul(a: Cx, b: Cx): Cx {
  if (a.im === 0 && b.im === 0) return C(a.re * b.re)
  return C(a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re)
}
export function cdiv(a: Cx, b: Cx): Cx {
  if (a.im === 0 && b.im === 0) return C(a.re / b.re)
  if (b.re === 0 && b.im === 0) return C(NaN, NaN)
  // algorithme de Smith (stable)
  if (Math.abs(b.re) >= Math.abs(b.im)) {
    const r = b.im / b.re, den = b.re + b.im * r
    return C((a.re + a.im * r) / den, (a.im - a.re * r) / den)
  }
  const r = b.re / b.im, den = b.re * r + b.im
  return C((a.re * r + a.im) / den, (a.im * r - a.re) / den)
}
export const cabs = (a: Cx) => (a.im === 0 ? Math.abs(a.re) : Math.hypot(a.re, a.im))
export const carg = (a: Cx) => Math.atan2(a.im, a.re)
export const cconj = (a: Cx) => C(a.re, -a.im)
export const isReal = (a: Cx) => a.im === 0 || Math.abs(a.im) <= 1e-14 * Math.max(1e-300, Math.abs(a.re))

export function cexp(a: Cx): Cx {
  if (a.im === 0) return C(Math.exp(a.re))
  const r = Math.exp(a.re)
  return C(r * Math.cos(a.im), r * Math.sin(a.im))
}
export function cln(a: Cx): Cx {
  if (a.im === 0 && a.re > 0) return C(Math.log(a.re))
  return C(Math.log(cabs(a)), carg(a))
}
export function csqrt(a: Cx): Cx {
  if (a.im === 0) return a.re >= 0 ? C(Math.sqrt(a.re)) : C(0, Math.sqrt(-a.re))
  const r = cabs(a)
  const re = Math.sqrt((r + a.re) / 2)
  const im = Math.sign(a.im) * Math.sqrt((r - a.re) / 2)
  return C(re, im)
}
export function cpow(a: Cx, b: Cx): Cx {
  if (b.im === 0 && Number.isInteger(b.re) && Math.abs(b.re) <= 64) {
    let n = Math.abs(b.re), res = C(1), base = a
    while (n) { if (n & 1) res = cmul(res, base); base = cmul(base, base); n >>= 1 }
    return b.re < 0 ? cdiv(C(1), res) : res
  }
  if (a.im === 0 && b.im === 0 && (a.re >= 0 || Number.isInteger(b.re))) return C(Math.pow(a.re, b.re))
  if (a.re === 0 && a.im === 0) return (b.re > 0) ? C(0) : C(NaN, NaN)
  return cexp(cmul(b, cln(a)))
}
const I = C(0, 1)
export function csin(a: Cx): Cx {
  if (a.im === 0) return C(Math.sin(a.re))
  return C(Math.sin(a.re) * Math.cosh(a.im), Math.cos(a.re) * Math.sinh(a.im))
}
export function ccos(a: Cx): Cx {
  if (a.im === 0) return C(Math.cos(a.re))
  return C(Math.cos(a.re) * Math.cosh(a.im), -Math.sin(a.re) * Math.sinh(a.im))
}
export function ctan(a: Cx): Cx { return cdiv(csin(a), ccos(a)) }
export function casin(a: Cx): Cx {
  if (a.im === 0 && Math.abs(a.re) <= 1) return C(Math.asin(a.re))
  // -i ln(iz + sqrt(1 - z²))
  const w = cln(cadd(cmul(I, a), csqrt(csub(C(1), cmul(a, a)))))
  return C(w.im, -w.re)
}
export function cacos(a: Cx): Cx {
  if (a.im === 0 && Math.abs(a.re) <= 1) return C(Math.acos(a.re))
  return csub(C(Math.PI / 2), casin(a))
}
export function catan(a: Cx): Cx {
  if (a.im === 0) return C(Math.atan(a.re))
  // i/2 * ln((i+z)/(i-z))
  const w = cln(cdiv(cadd(I, a), csub(I, a)))
  return C(-w.im / 2, w.re / 2)
}
export function csinh(a: Cx): Cx { return a.im === 0 ? C(Math.sinh(a.re)) : cmul(C(0, -1), csin(cmul(I, a))) }
export function ccosh(a: Cx): Cx { return a.im === 0 ? C(Math.cosh(a.re)) : ccos(cmul(I, a)) }
export function ctanh(a: Cx): Cx { return a.im === 0 ? C(Math.tanh(a.re)) : cdiv(csinh(a), ccosh(a)) }
export function casinh(a: Cx): Cx {
  if (a.im === 0) return C(Math.asinh(a.re))
  return cln(cadd(a, csqrt(cadd(cmul(a, a), C(1)))))
}
export function cacosh(a: Cx): Cx {
  if (a.im === 0 && a.re >= 1) return C(Math.acosh(a.re))
  return cln(cadd(a, cmul(csqrt(cadd(a, C(1))), csqrt(csub(a, C(1))))))
}
export function catanh(a: Cx): Cx {
  if (a.im === 0 && Math.abs(a.re) < 1) return C(Math.atanh(a.re))
  return cmul(C(0.5), csub(cln(cadd(C(1), a)), cln(csub(C(1), a))))
}
