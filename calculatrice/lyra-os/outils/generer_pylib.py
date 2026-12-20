#!/usr/bin/env python3
"""Lyra : range les modules écrits en Python (python/lib) dans python/lyra_pylib.c.

Les lignes vides et les commentaires seuls sont retirés pour gagner de la place.
Lancer depuis le dossier lyra-os : python3 outils/generer_pylib.py
"""
import os

ICI = os.path.dirname(os.path.abspath(__file__))
LIB = os.path.join(ICI, "..", "python", "lib")
SORTIE = os.path.join(ICI, "..", "python", "lyra_pylib.c")


def compacte(texte):
    lignes = []
    for l in texte.splitlines():
        if not l.strip() or l.strip().startswith("#"):
            continue
        lignes.append(l.rstrip())
    return "\n".join(lignes) + "\n"


def chaine_c(texte):
    morceaux = []
    for l in texte.splitlines(keepends=True):
        e = l.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")
        morceaux.append('    "%s"' % e)
    return "\n".join(morceaux) if morceaux else '    ""'


fichiers = []
for racine, _, noms in os.walk(LIB):
    for n in sorted(noms):
        if n.endswith(".py"):
            chemin = os.path.join(racine, n)
            fichiers.append(os.path.relpath(chemin, LIB).replace(os.sep, "/"))
fichiers.sort()

with open(SORTIE, "w", encoding="utf-8") as f:
    f.write("// Fichier produit par outils/generer_pylib.py à partir de python/lib : ne pas modifier.\n")
    f.write("#include <stddef.h>\n\n")
    f.write("const char *const LYRA_PY_LIB[] = {\n")
    for nom in fichiers:
        with open(os.path.join(LIB, nom), encoding="utf-8") as g:
            src = compacte(g.read())
        f.write('    "%s",\n%s,\n' % (nom, chaine_c(src)))
    f.write("    NULL,\n};\n")
print("ecrit", SORTIE, len(fichiers), "modules")
