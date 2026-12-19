// Tableau périodique : 118 éléments.
// Format : symbole|nom|masse molaire (g/mol, [x] = isotope le plus stable)|électronégativité de Pauling|famille
export type Family = 'alc' | 'ate' | 'tra' | 'pst' | 'mtd' | 'nmt' | 'hal' | 'gnb' | 'lan' | 'act' | 'inc'

export const FAMILY_NAME: Record<Family, string> = {
  alc: 'Métal alcalin', ate: 'Métal alcalino-terreux', tra: 'Métal de transition', pst: 'Métal pauvre',
  mtd: 'Métalloïde', nmt: 'Non-métal', hal: 'Halogène', gnb: 'Gaz noble', lan: 'Lanthanide', act: 'Actinide', inc: 'Propriétés inconnues',
}
export const FAMILY_COLOR: Record<Family, string> = {
  alc: '#ffc4b3', ate: '#ffdcae', tra: '#f6e9b5', pst: '#d3e8c2', mtd: '#bfe7dc', nmt: '#c9def8',
  hal: '#ddd2f8', gnb: '#f4cfe4', lan: '#cdebf2', act: '#e5dcf0', inc: '#e4e8ec',
}

const RAW = `H|Hydrogène|1.008|2.20|nmt
He|Hélium|4.0026||gnb
Li|Lithium|6.94|0.98|alc
Be|Béryllium|9.0122|1.57|ate
B|Bore|10.81|2.04|mtd
C|Carbone|12.011|2.55|nmt
N|Azote|14.007|3.04|nmt
O|Oxygène|15.999|3.44|nmt
F|Fluor|18.998|3.98|hal
Ne|Néon|20.180||gnb
Na|Sodium|22.990|0.93|alc
Mg|Magnésium|24.305|1.31|ate
Al|Aluminium|26.982|1.61|pst
Si|Silicium|28.085|1.90|mtd
P|Phosphore|30.974|2.19|nmt
S|Soufre|32.06|2.58|nmt
Cl|Chlore|35.45|3.16|hal
Ar|Argon|39.948||gnb
K|Potassium|39.098|0.82|alc
Ca|Calcium|40.078|1.00|ate
Sc|Scandium|44.956|1.36|tra
Ti|Titane|47.867|1.54|tra
V|Vanadium|50.942|1.63|tra
Cr|Chrome|51.996|1.66|tra
Mn|Manganèse|54.938|1.55|tra
Fe|Fer|55.845|1.83|tra
Co|Cobalt|58.933|1.88|tra
Ni|Nickel|58.693|1.91|tra
Cu|Cuivre|63.546|1.90|tra
Zn|Zinc|65.38|1.65|tra
Ga|Gallium|69.723|1.81|pst
Ge|Germanium|72.630|2.01|mtd
As|Arsenic|74.922|2.18|mtd
Se|Sélénium|78.971|2.55|nmt
Br|Brome|79.904|2.96|hal
Kr|Krypton|83.798|3.00|gnb
Rb|Rubidium|85.468|0.82|alc
Sr|Strontium|87.62|0.95|ate
Y|Yttrium|88.906|1.22|tra
Zr|Zirconium|91.224|1.33|tra
Nb|Niobium|92.906|1.6|tra
Mo|Molybdène|95.95|2.16|tra
Tc|Technétium|[98]|1.9|tra
Ru|Ruthénium|101.07|2.2|tra
Rh|Rhodium|102.91|2.28|tra
Pd|Palladium|106.42|2.20|tra
Ag|Argent|107.87|1.93|tra
Cd|Cadmium|112.41|1.69|tra
In|Indium|114.82|1.78|pst
Sn|Étain|118.71|1.96|pst
Sb|Antimoine|121.76|2.05|mtd
Te|Tellure|127.60|2.1|mtd
I|Iode|126.90|2.66|hal
Xe|Xénon|131.29|2.6|gnb
Cs|Césium|132.91|0.79|alc
Ba|Baryum|137.33|0.89|ate
La|Lanthane|138.91|1.10|lan
Ce|Cérium|140.12|1.12|lan
Pr|Praséodyme|140.91|1.13|lan
Nd|Néodyme|144.24|1.14|lan
Pm|Prométhium|[145]|1.13|lan
Sm|Samarium|150.36|1.17|lan
Eu|Europium|151.96|1.2|lan
Gd|Gadolinium|157.25|1.20|lan
Tb|Terbium|158.93|1.2|lan
Dy|Dysprosium|162.50|1.22|lan
Ho|Holmium|164.93|1.23|lan
Er|Erbium|167.26|1.24|lan
Tm|Thulium|168.93|1.25|lan
Yb|Ytterbium|173.05|1.1|lan
Lu|Lutécium|174.97|1.27|lan
Hf|Hafnium|178.49|1.3|tra
Ta|Tantale|180.95|1.5|tra
W|Tungstène|183.84|2.36|tra
Re|Rhénium|186.21|1.9|tra
Os|Osmium|190.23|2.2|tra
Ir|Iridium|192.22|2.20|tra
Pt|Platine|195.08|2.28|tra
Au|Or|196.97|2.54|tra
Hg|Mercure|200.59|2.00|tra
Tl|Thallium|204.38|1.62|pst
Pb|Plomb|207.2|2.33|pst
Bi|Bismuth|208.98|2.02|pst
Po|Polonium|[209]|2.0|pst
At|Astate|[210]|2.2|hal
Rn|Radon|[222]|2.2|gnb
Fr|Francium|[223]|0.7|alc
Ra|Radium|[226]|0.9|ate
Ac|Actinium|[227]|1.1|act
Th|Thorium|232.04|1.3|act
Pa|Protactinium|231.04|1.5|act
U|Uranium|238.03|1.38|act
Np|Neptunium|[237]|1.36|act
Pu|Plutonium|[244]|1.28|act
Am|Américium|[243]|1.13|act
Cm|Curium|[247]|1.28|act
Bk|Berkélium|[247]|1.3|act
Cf|Californium|[251]|1.3|act
Es|Einsteinium|[252]|1.3|act
Fm|Fermium|[257]|1.3|act
Md|Mendélévium|[258]|1.3|act
No|Nobélium|[259]|1.3|act
Lr|Lawrencium|[266]||act
Rf|Rutherfordium|[267]||tra
Db|Dubnium|[268]||tra
Sg|Seaborgium|[269]||tra
Bh|Bohrium|[270]||tra
Hs|Hassium|[269]||tra
Mt|Meitnérium|[278]||inc
Ds|Darmstadtium|[281]||inc
Rg|Roentgenium|[282]||inc
Cn|Copernicium|[285]||inc
Nh|Nihonium|[286]||inc
Fl|Flérovium|[289]||inc
Mc|Moscovium|[290]||inc
Lv|Livermorium|[293]||inc
Ts|Tennesse|[294]||inc
Og|Oganesson|[294]||inc`

export interface Element {
  z: number; sym: string; name: string; mass: string; massNum: number; en: number | null; fam: Family
  period: number; group: number | null; row: number; col: number; block: 's' | 'p' | 'd' | 'f'
  state: 'Solide' | 'Liquide' | 'Gaz' | 'Inconnu'
}

const GASES = new Set(['H', 'He', 'N', 'O', 'F', 'Ne', 'Cl', 'Ar', 'Kr', 'Xe', 'Rn'])
const LIQUIDS = new Set(['Br', 'Hg'])

function position(z: number): { period: number; group: number | null; row: number; col: number } {
  if (z <= 2) return { period: 1, group: z === 1 ? 1 : 18, row: 0, col: z === 1 ? 0 : 17 }
  const small = (start: number, period: number) => {
    const i = z - start // 1..8
    const g = i <= 2 ? i : i + 10
    return { period, group: g, row: period - 1, col: g - 1 }
  }
  if (z <= 10) return small(2, 2)
  if (z <= 18) return small(10, 3)
  if (z <= 36) return { period: 4, group: z - 18, row: 3, col: z - 19 }
  if (z <= 54) return { period: 5, group: z - 36, row: 4, col: z - 37 }
  const big = (start: number, period: number, fRow: number) => {
    const i = z - start // 1..32
    if (i <= 2) return { period, group: i, row: period - 1, col: i - 1 }
    if (i <= 17) return { period, group: null, row: fRow, col: i - 1 }
    const g = i - 14
    return { period, group: g, row: period - 1, col: g - 1 }
  }
  if (z <= 86) return big(54, 6, 8)
  return big(86, 7, 9)
}

export const ELEMENTS: Element[] = RAW.split('\n').map((line, i) => {
  const [sym, name, mass, en, fam] = line.split('|')
  const z = i + 1
  const pos = position(z)
  const block = pos.group === null ? 'f' : pos.group <= 2 || z === 2 ? 's' : pos.group >= 13 ? 'p' : 'd'
  return {
    z, sym, name, mass, massNum: parseFloat(mass.replace(/[[\]]/g, '')), en: en ? parseFloat(en) : null, fam: fam as Family,
    ...pos, block, state: GASES.has(sym) ? 'Gaz' : LIQUIDS.has(sym) ? 'Liquide' : z > 100 ? 'Inconnu' : 'Solide',
  }
})

// ---------- configuration électronique ----------
const ORDER = ['1s', '2s', '2p', '3s', '3p', '4s', '3d', '4p', '5s', '4d', '5p', '6s', '4f', '5d', '6p', '7s', '5f', '6d', '7p']
const CAP: Record<string, number> = { s: 2, p: 6, d: 10, f: 14 }
// exceptions à la règle de Klechkowski (couches de valence)
const EXCEPTIONS: Record<number, Record<string, number>> = {
  24: { '3d': 5, '4s': 1 }, 29: { '3d': 10, '4s': 1 }, 41: { '4d': 4, '5s': 1 }, 42: { '4d': 5, '5s': 1 },
  44: { '4d': 7, '5s': 1 }, 45: { '4d': 8, '5s': 1 }, 46: { '4d': 10, '5s': 0 }, 47: { '4d': 10, '5s': 1 },
  57: { '4f': 0, '5d': 1 }, 58: { '4f': 1, '5d': 1 }, 64: { '4f': 7, '5d': 1 }, 78: { '5d': 9, '6s': 1 }, 79: { '5d': 10, '6s': 1 },
  89: { '5f': 0, '6d': 1 }, 90: { '5f': 0, '6d': 2 }, 91: { '5f': 2, '6d': 1 }, 92: { '5f': 3, '6d': 1 }, 93: { '5f': 4, '6d': 1 },
  96: { '5f': 7, '6d': 1 }, 103: { '6d': 0, '7p': 1 },
}
export function occupation(z: number): Record<string, number> {
  const occ: Record<string, number> = {}
  let left = z
  for (const o of ORDER) { if (!left) break; const n = Math.min(CAP[o[1]], left); occ[o] = n; left -= n }
  const ex = EXCEPTIONS[z]
  if (ex) for (const [k, v] of Object.entries(ex)) { if (v) occ[k] = v; else delete occ[k] }
  return occ
}
const SUP = (n: number) => String(n).split('').map((c) => '⁰¹²³⁴⁵⁶⁷⁸⁹'[+c]).join('')
const L = 'spdf'
const sortOrb = (a: string, b: string) => +a[0] - +b[0] || L.indexOf(a[1]) - L.indexOf(b[1])
const CORES: [number, string][] = [[86, 'Rn'], [54, 'Xe'], [36, 'Kr'], [18, 'Ar'], [10, 'Ne'], [2, 'He']]
export function configuration(z: number, condensed = true): string {
  const occ = occupation(z)
  const core = condensed ? CORES.find(([cz]) => z > cz) : undefined
  const coreOcc = core ? occupation(core[0]) : {}
  const orbs = Object.keys(occ).filter((o) => occ[o] !== coreOcc[o]).sort(sortOrb)
  return (core ? `[${core[1]}] ` : '') + orbs.map((o) => o + SUP(occ[o])).join(' ')
}
export function shells(z: number): number[] {
  const occ = occupation(z)
  const out: number[] = []
  for (const [o, n] of Object.entries(occ)) { const k = +o[0] - 1; out[k] = (out[k] ?? 0) + n }
  return Array.from(out, (x) => x ?? 0)
}
