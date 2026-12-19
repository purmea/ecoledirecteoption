// Rationnels exacts (BigInt) pour les calculs sans perte de précision.
export interface Rat { n: bigint; d: bigint }

const abs = (a: bigint) => (a < 0n ? -a : a)
export function gcd(a: bigint, b: bigint): bigint {
  a = abs(a); b = abs(b)
  while (b) { const t = a % b; a = b; b = t }
  return a
}
export function rat(n: bigint, d: bigint = 1n): Rat {
  if (d === 0n) throw new Error('div0')
  if (d < 0n) { n = -n; d = -d }
  const g = gcd(n, d) || 1n
  return { n: n / g, d: d / g }
}
export const R0 = rat(0n), R1 = rat(1n)
export const radd = (a: Rat, b: Rat) => rat(a.n * b.d + b.n * a.d, a.d * b.d)
export const rsub = (a: Rat, b: Rat) => rat(a.n * b.d - b.n * a.d, a.d * b.d)
export const rmul = (a: Rat, b: Rat) => rat(a.n * b.n, a.d * b.d)
export const rdiv = (a: Rat, b: Rat) => rat(a.n * b.d, a.d * b.n)
export const rneg = (a: Rat): Rat => ({ n: -a.n, d: a.d })
export const risZero = (a: Rat) => a.n === 0n
export const risInt = (a: Rat) => a.d === 1n
export const rcmp = (a: Rat, b: Rat) => { const x = a.n * b.d - b.n * a.d; return x < 0n ? -1 : x > 0n ? 1 : 0 }

export function bitlen(a: bigint) { return abs(a).toString(2).length }
export function rtooBig(a: Rat) { return bitlen(a.n) > 3000 || bitlen(a.d) > 3000 }

export function rpow(a: Rat, e: bigint): Rat {
  if (e === 0n) return R1
  if (e < 0n) { if (a.n === 0n) throw new Error('div0'); a = rat(a.d, a.n); e = -e }
  // garde-fou : taille du résultat
  const est = (bitlen(a.n) + bitlen(a.d)) * Number(e)
  if (est > 6000) throw new Error('big')
  return rat(a.n ** e, a.d ** e)
}

export function rnum(a: Rat): number {
  const bn = bitlen(a.n), bd = bitlen(a.d)
  if (bn < 1000 && bd < 1000) return Number(a.n) / Number(a.d)
  const shift = BigInt(Math.max(bn, bd) - 900)
  const n = a.n >> shift, d = a.d >> shift
  if (d === 0n) return a.n > 0n ? Infinity : -Infinity
  return Number(n) / Number(d)
}

// Chaîne décimale (ex. "12.5", "3ᴇ-4") -> rationnel exact
export function ratFromDecimal(s: string): Rat | null {
  const m = /^(\d*)(?:\.(\d*))?(?:ᴇ([+-]?\d+))?$/.exec(s)
  if (!m) return null
  const ip = m[1] || '0', fp = m[2] || '', ex = m[3] ? parseInt(m[3], 10) : 0
  if (Math.abs(ex) > 400) return null
  let n = BigInt(ip + fp), d = 10n ** BigInt(fp.length)
  if (ex > 0) n *= 10n ** BigInt(ex)
  else if (ex < 0) d *= 10n ** BigInt(-ex)
  return rat(n, d)
}

// Meilleure approximation rationnelle (fractions continues) avec dénominateur borné
export function approxRat(x: number, maxDen: number, tol: number): [number, number] | null {
  if (!isFinite(x)) return null
  const sign = x < 0 ? -1 : 1
  let a = Math.abs(x)
  let h0 = 0, h1 = 1, k0 = 1, k1 = 0
  let v = a
  for (let i = 0; i < 40; i++) {
    const ai = Math.floor(v)
    const h2 = ai * h1 + h0, k2 = ai * k1 + k0
    if (k2 > maxDen) break
    h0 = h1; h1 = h2; k0 = k1; k1 = k2
    if (Math.abs(a - h1 / k1) <= tol * Math.max(1, a)) return [sign * h1, k1]
    const f = v - ai
    if (f < 1e-15) break
    v = 1 / f
  }
  if (k1 > 0 && Math.abs(a - h1 / k1) <= tol * Math.max(1, a)) return [sign * h1, k1]
  return null
}
