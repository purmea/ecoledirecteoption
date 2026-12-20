#!/usr/bin/env python3
"""Lyra : génère src/res_elements.c (tableau périodique) à partir des données
du paquet Python « mendeleev » (licence MIT) : pip install mendeleev

Les noms français sont écrits ici. Les grandeurs physiques viennent de
mendeleev ; NAN quand la valeur n'est pas connue."""
import math
import os
import re

from mendeleev.fetch import fetch_ionization_energies, fetch_table

NOMS = """Hydrogène Hélium Lithium Béryllium Bore Carbone Azote Oxygène Fluor Néon
Sodium Magnésium Aluminium Silicium Phosphore Soufre Chlore Argon Potassium Calcium
Scandium Titane Vanadium Chrome Manganèse Fer Cobalt Nickel Cuivre Zinc
Gallium Germanium Arsenic Sélénium Brome Krypton Rubidium Strontium Yttrium Zirconium
Niobium Molybdène Technétium Ruthénium Rhodium Palladium Argent Cadmium Indium Étain
Antimoine Tellure Iode Xénon Césium Baryum Lanthane Cérium Praséodyme Néodyme
Prométhium Samarium Europium Gadolinium Terbium Dysprosium Holmium Erbium Thulium Ytterbium
Lutécium Hafnium Tantale Tungstène Rhénium Osmium Iridium Platine Or Mercure
Thallium Plomb Bismuth Polonium Astate Radon Francium Radium Actinium Thorium
Protactinium Uranium Neptunium Plutonium Américium Curium Berkélium Californium Einsteinium Fermium
Mendélévium Nobélium Lawrencium Rutherfordium Dubnium Seaborgium Bohrium Hassium Meitnérium Darmstadtium
Roentgenium Copernicium Nihonium Flérovium Moscovium Livermorium Tennesse Oganesson""".split()
assert len(NOMS) == 118

# Familles dans l'ordre de l'application (voir app_elements.c)
FAMILLES = {
    "Alkali metals": 0, "Alkaline earth metals": 1, "Transition metals": 2,
    "Poor metals": 3, "Metalloids": 4, "Nonmetals": 5, "Halogens": 6,
    "Noble gases": 7, "Lanthanides": 8, "Actinides": 9,
}
EXPOSANTS = str.maketrans("0123456789", "⁰¹²³⁴⁵⁶⁷⁸⁹")


def config(s):
    # « [Ar] 3d6 4s2 » → « [Ar] 3d⁶ 4s² » ; une sous-couche sans nombre compte 1 électron
    def sous_couche(m):
        return m.group(1) + (m.group(2) or "1").translate(EXPOSANTS)
    return re.sub(r"(\d[spdf])(\d+)?", sous_couche, s)


def c_texte(s):
    out = ""
    for octet in s.encode("utf-8"):
        out += chr(octet) if 32 <= octet < 127 and chr(octet) not in '"\\' else "\\x%02x" % octet
    # une séquence \x suivie d'un chiffre hexadécimal serait mal lue : on coupe la chaîne
    return '"' + re.sub(r'(\\x[0-9a-f]{2})(?=[0-9a-fA-F])', r'\1""', out) + '"'


def nombre(v, chiffres=6):
    if v is None or (isinstance(v, float) and math.isnan(v)):
        return "NAN"
    return ("%%.%dg" % chiffres) % v


def main():
    t = fetch_table("elements").set_index("atomic_number")
    series = fetch_table("series").set_index("id")["name"]
    pt = fetch_table("phasetransitions")
    ie = fetch_ionization_energies(degree=1)["IE1"]
    lignes = []
    for z in range(1, 119):
        e = t.loc[z]
        fam = FAMILLES.get(series.get(e.series_id), 10)
        if 57 <= z <= 71:
            fam, col, rang = 8, 2 + z - 57, 8
        elif 89 <= z <= 103:
            fam, col, rang = 9, 2 + z - 89, 9
        else:
            col, rang = int(e.group_id) - 1, int(e.period) - 1
        fusion = ebullition = float("nan")
        for _, p in pt[pt.atomic_number == z].iterrows():
            if math.isnan(fusion) and p.melting_point == p.melting_point:
                fusion = p.melting_point - 273.15
            if math.isnan(ebullition) and p.boiling_point == p.boiling_point:
                ebullition = p.boiling_point - 273.15
        groupe = int(e.group_id) if e.group_id == e.group_id else 0  # 0 : pas de groupe (bloc f)
        champs = [
            c_texte(e.symbol), c_texte(NOMS[z - 1]), c_texte(config(e.electronic_configuration)),
            nombre(e.atomic_weight, 7), nombre(e.en_pauling, 3), nombre(fusion, 5), nombre(ebullition, 5),
            nombre(e.density, 5), nombre(e.atomic_radius, 4), nombre(ie.get(z), 5), nombre(e.electron_affinity, 5),
            str(groupe), str(int(e.period)), "'%s'" % e.block, str(fam), str(col), str(rang),
        ]
        lignes.append("    {" + ", ".join(champs) + "},")
    racine = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    with open(os.path.join(racine, "src", "res_elements.c"), "w", encoding="utf-8") as f:
        f.write("// Lyra : données des éléments chimiques (fichier généré par outils/generer_elements.py).\n")
        f.write("// Grandeurs : paquet Python mendeleev (licence MIT). Noms français : Lyra.\n")
        f.write('#include "compat.h"\n#include <math.h>\n\n#include "elements.h"\n\n')
        f.write("const element_t ELEMENTS[NELEM] = {\n")
        f.write("\n".join(lignes))
        f.write("\n};\n")


if __name__ == "__main__":
    main()
