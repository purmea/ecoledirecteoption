// Icônes originales des applications Lyra.
import type { ReactNode } from 'react'

const Tile = ({ bg, children, light }: { bg: string; children: ReactNode; light?: boolean }) => (
  <svg viewBox="0 0 48 48" className="app-icon">
    <defs>
      <linearGradient id={'g' + bg.replace('#', '')} x1="0" y1="0" x2="0" y2="1">
        <stop offset="0" stopColor={bg} stopOpacity={light ? 1 : 0.92} />
        <stop offset="1" stopColor={bg} />
      </linearGradient>
    </defs>
    <rect x="1" y="1" width="46" height="46" rx="12" fill={light ? '#fff' : `url(#g${bg.replace('#', '')})`} stroke={light ? '#d5dce3' : 'none'} />
    {children}
  </svg>
)
const T = { teal: '#0E8A7E', indigo: '#4C55C9', coral: '#E8604C', amber: '#E3A12F', slate: '#3B4656', mint: '#23A88F', ink: '#1B2430' }

export const ICONS: Record<string, ReactNode> = {
  calculs: (
    <svg viewBox="0 0 48 48" className="app-icon">
      <defs><clipPath id="calc-clip"><rect x="1" y="1" width="46" height="46" rx="12" /></clipPath></defs>
      <g clipPath="url(#calc-clip)">
        <rect x="1" y="1" width="46" height="46" fill="#fff" />
        <rect x="1" y="24" width="23" height="23" fill="#F5B80B" />
        <path d="M24 1 V47 M1 24 H47" stroke="#d5dce3" strokeWidth="1.5" />
      </g>
      <rect x="1" y="1" width="46" height="46" rx="12" fill="none" stroke="#d5dce3" />
      <g stroke={T.ink} strokeWidth="2.6" strokeLinecap="round">
        <path d="M12.5 7.5 V17.5 M7.5 12.5 H17.5" />
        <path d="M30.5 12.5 H40.5" />
        <path d="M31.8 31.8 L39.2 39.2 M39.2 31.8 L31.8 39.2" />
        <path d="M7.5 32.5 H17.5 M7.5 38.5 H17.5" />
      </g>
    </svg>
  ),
  grapheur: (
    <Tile bg="#fff" light>
      <path d={[9, 16, 32, 39].map((v) => `M${v} 4 V44 M4 ${v} H44`).join(' ')} stroke="#e1e6ec" strokeWidth="1.2" />
      <path d="M24 4 V44 M4 24 H44" stroke="#9aa6b2" strokeWidth="1.5" />
      <path d="M6 33 C 12 12, 18 12, 24 24 S 36 36, 42 14" fill="none" stroke={T.indigo} strokeWidth="3" strokeLinecap="round" />
    </Tile>
  ),
  python: (
    <Tile bg={T.ink}>
      <text x="9" y="22" fontSize="11" fontFamily="IBM Plex Mono" fontWeight="700" fill="#7EE3D2">&gt;&gt;&gt;</text>
      <rect x="9" y="27" width="20" height="3" rx="1.5" fill="#fff" opacity=".85" />
      <rect x="9" y="33" width="13" height="3" rx="1.5" fill="#fff" opacity=".5" />
      <rect x="31" y="26" width="3" height="11" rx="1" fill="#FF8A73" />
    </Tile>
  ),
  statistiques: (
    <Tile bg="#fff" light>
      <path d="M8 24 H15 M33 24 H40 M8 19 V29 M40 19 V29" stroke={T.slate} strokeWidth="2" strokeLinecap="round" />
      <rect x="15" y="15" width="18" height="18" rx="2.5" fill={T.teal} />
      <path d="M23 15 V33" stroke="#fff" strokeWidth="2" />
    </Tile>
  ),
  probabilites: (
    <Tile bg={T.coral}>
      <rect x="11" y="11" width="26" height="26" rx="6" fill="#fff" />
      {[[17, 17], [31, 17], [24, 24], [17, 31], [31, 31]].map(([x, y]) => <circle key={x + '-' + y} cx={x} cy={y} r="2.6" fill={T.coral} />)}
    </Tile>
  ),
  equations: (
    <Tile bg={T.amber}>
      <text x="24" y="30" textAnchor="middle" fontSize="15" fontFamily="IBM Plex Mono" fontWeight="700" fill="#fff">x=?</text>
    </Tile>
  ),
  suites: (
    <Tile bg="#fff" light>
      <path d="M9 39 H40 M9 39 V9" stroke="#b6c0cb" strokeWidth="1.6" />
      {[[14, 34], [20, 29], [26, 25], [32, 22], [38, 20]].map(([x, y]) => <circle key={x} cx={x} cy={y} r="2.8" fill={T.indigo} />)}
      <text x="13" y="20" fontSize="10" fontFamily="IBM Plex Sans" fontStyle="italic" fontWeight="600" fill={T.indigo}>uₙ</text>
    </Tile>
  ),
  regressions: (
    <Tile bg={T.slate}>
      {[[12, 34], [17, 27], [22, 29], [27, 21], [32, 19], [37, 13]].map(([x, y]) => <rect key={x} x={x - 2.2} y={y - 2.2} width="4.4" height="4.4" rx="1" fill="#9FE6D9" />)}
      <path d="M9 37 Q 24 26 40 10" fill="none" stroke="#FFB4A6" strokeWidth="2.4" strokeLinecap="round" />
    </Tile>
  ),
  elements: (
    <Tile bg={T.mint}>
      <rect x="11" y="10" width="26" height="28" rx="4" fill="none" stroke="#fff" strokeWidth="2" />
      <text x="15" y="18" fontSize="7" fontFamily="IBM Plex Mono" fill="#fff">26</text>
      <text x="24" y="32" textAnchor="middle" fontSize="13" fontFamily="IBM Plex Sans" fontWeight="700" fill="#fff">Fe</text>
    </Tile>
  ),
  inference: (
    <Tile bg="#fff" light>
      <path d="M30 36 C 32 28, 34 22, 35.5 21 L35.5 36 Z" fill={T.coral} opacity=".85" />
      <path d="M7 36 C 15 35, 17 12, 24 12 S 33 35, 41 36" fill="none" stroke={T.indigo} strokeWidth="2.4" strokeLinecap="round" />
      <path d="M7 37 H41" stroke="#b6c0cb" strokeWidth="1.4" />
    </Tile>
  ),
  finance: (
    <Tile bg="#1F7A55">
      <text x="17" y="31" textAnchor="middle" fontSize="17" fontFamily="IBM Plex Sans" fontWeight="700" fill="#fff">%</text>
      <path d="M27 33 L33 25 L36 28 L41 19" fill="none" stroke="#B9F5D8" strokeWidth="2.4" strokeLinecap="round" strokeLinejoin="round" />
      <path d="M37 19 H41 V23" fill="none" stroke="#B9F5D8" strokeWidth="2.4" strokeLinecap="round" strokeLinejoin="round" />
    </Tile>
  ),
  parametres: (
    <Tile bg={T.slate}>
      <g transform="translate(24 24)">
        {Array.from({ length: 8 }, (_, i) => <rect key={i} x="-2.6" y="-14" width="5.2" height="6" rx="1.2" fill="#E4EAF0" transform={`rotate(${i * 45})`} />)}
        <circle r="9.5" fill="#E4EAF0" />
        <circle r="4" fill={T.slate} />
      </g>
    </Tile>
  ),
}
