# Lyra, système pour calculatrice NumWorks

Lyra est un système original pour la calculatrice NumWorks : la calculatrice démarre
directement sur Lyra (écran d'accueil, applications, réglages), avec sa propre police,
ses propres icônes et sa couleur jaune. Le code est entièrement écrit pour Lyra ; seule la
couche matérielle « Ion » du dépôt public NumWorks (écran, clavier, batterie, démarrage) est
utilisée pour parler à la calculatrice.

Ce n'est pas un produit NumWorks. Lyra s'installe avec le mécanisme prévu par NumWorks pour
les logiciels non officiels : le système officiel reste en mémoire et revient dès qu'on
appuie sur le bouton RESET.

## Ce qui marche

| Application   | Ce qu'elle fait |
|---------------|-----------------|
| Calculs       | résultats exacts (fractions, racines, multiples de π) et valeur décimale, affichage en 2D ou en ligne, nombres complexes exacts (`arg(1+i)` = π/4, forme algébrique ou exponentielle), matrices (`[[1,2][3,4]]`, `det`, `inverse`, `transpose`, `trace`, `ref`, `rref`, `identity`), listes (`{1,2,3}`, `mean`, `med`, `min`, `max`, `sort`, `var`, `stddev`, `sequence`), unités (`3_km`, `2_h→_min`, `5_N×2_m` = 10 J), dérivées, intégrales, sommes et produits (Σ, Π, ∫), binaire et hexadécimal (`0b101`, `0x1F`), variables (`3→a`), « plus de résultats » (flèche droite), historique, boîte à outils par catégories, `ans` |
| Grapheur      | 4 fonctions ; onglets Expressions / Graphique / Tableau ; curseur, zoom, zoom automatique, repère orthonormé, fenêtre, aller à x, zéros, extremums ; tableau de valeurs |
| Python        | MicroPython 1.29 ; liste des scripts (créer, renommer, supprimer, importation automatique), éditeur avec couleurs et retrait automatique, boîte à outils par thèmes, console avec historique ; modules `math`, `cmath`, `random`, `kandinsky` (dessin), `turtle`, `matplotlib.pyplot`, `ion` (clavier), `time` ; la touche retour interrompt un programme |
| Statistiques  | 3 séries (valeurs, effectifs) ; histogramme, boîte à moustaches, tableau des statistiques (moyenne, écart type, quartiles, médiane…) |
| Probabilités  | lois binomiale, normale, Student, khi deux, Fisher, Poisson, géométrique, hypergéométrique, exponentielle, uniforme ; P(X ≤ a), P(X ≥ a), P(a ≤ X ≤ b) avec la courbe |
| Inférence     | tests de significativité et intervalles de confiance : une ou deux proportions, une ou deux moyennes (t), une moyenne (z), adéquation du khi deux |
| Équations     | systèmes à 2 ou 3 inconnues, polynômes de degré 2 et 3 (solutions exactes et discriminant), équation f(x) = g(x) sur un intervalle |
| Suites        | u, v, w : explicites ou récurrentes d'ordre 1 ou 2 ; graphique (points), tableau, somme des termes |
| Régressions   | 3 séries ; nuage de points ; modèles affine, proportionnel, polynômes de degré 2 à 4, logarithmique, exponentiel, puissance, logistique, trigonométrique ; coefficients et r² |
| Éléments      | tableau périodique des 118 éléments (familles en couleur), fiche de chaque élément, recherche par nom, symbole ou numéro |
| Finance       | intérêts simples et composés (N, I%, PV, Pmt, FV, P/Y, C/Y) : calcule l'inconnue choisie |
| Paramètres    | unité d'angle (radians, degrés, grades), format du résultat (décimal, scientifique, ingénieur, chiffres significatifs), format d'écriture (naturelle, en ligne), forme complexe (réel, algébrique, exponentielle), luminosité (curseur), LED (éteinte, bleue, violette, blanche, cyan ; jamais rouge, verte ni jaune-vert, couleurs du mode examen), mise en veille, accessibilité (mode sombre), police Python, langue, pays, à propos (version du système officiel, numéro de série), restaurer la calculatrice. Pas de mode examen. La touche maison revient au menu de Lyra. |

Le reste du système : écran d'accueil à 3 colonnes qui défile, barre d'état avec batterie
(et charge), touche Maison pour revenir à l'accueil, touche On/Off pour éteindre, baisse de
la luminosité puis mise en veille après le délai choisi dans les Paramètres (pas quand la
calculatrice est branchée). L'écran est dessiné en mémoire puis envoyé d'un seul coup, sans effet de
balayage. Pendant que Python tourne, sa mémoire prend la place de cette image : l'écran est
alors dessiné par petits rectangles, toujours sans balayage.

Les données (historique, fonctions, séries, suites, scripts, réglages) sont gardées dans
la mémoire de stockage de la calculatrice, comme pour le système officiel ; un RESET ou une
nouvelle installation les efface.

## Installer

Il faut la page `installer-lyra.html` (créée par `construire.sh`, voir plus bas).

1. Sur la calculatrice (système officiel), noter la version : Paramètres > À propos.
2. Ouvrir `installer-lyra.html` avec Google Chrome ou Microsoft Edge sur un ordinateur
   (WebUSB n'existe pas dans Firefox ni Safari). Fermer les onglets my.numworks.com.
3. Taper la version notée dans la case prévue (26.4.1 par défaut).
4. Brancher la calculatrice en USB, cliquer sur « Installer Lyra » et choisir la
   calculatrice. La page reconnaît le modèle (n0110, n0115 ou n0120) et l'emplacement libre,
   écrit Lyra puis la lance.
5. La calculatrice affiche l'avertissement « UNOFFICIAL SOFTWARE » de NumWorks : appuyer
   sur une touche pour démarrer Lyra.

Pourquoi la version : le système officiel ne lance un logiciel non officiel que si
celui-ci annonce exactement la même version que lui (sinon il affiche « OFFICIAL UPGRADE
REQUIRED »). La page écrit la version tapée dans l'en-tête de Lyra avant de l'envoyer. Les
appels entre Lyra et le système (`svcall.h`, `userland_header.h`, `kernel_header.h`,
`trampoline.h` du dépôt public) sont identiques en 25.2.2 et en 26.1.0 : Lyra est prévue pour
les versions 25 et 26. Une autre version peut être tapée, sans garantie.

En cas de problème, la page dit quoi faire (écran « Calculatrice connectée » absent, câble
qui ne transfère pas les données, autre onglet qui utilise la calculatrice, logiciel non
officiel déjà en marche…).

L'installation efface la plupart des données de la calculatrice (scripts Python compris).

## Revenir au système officiel, mode examen

Lyra n'a pas de mode examen et ne prétend pas en avoir. Pour un examen, ou pour retrouver le
système officiel, appuyer sur le bouton RESET au dos de la calculatrice : elle redémarre sur
le système NumWorks. Une batterie complètement vide peut avoir le même effet. Pour remettre Lyra, il
suffit de refaire l'installation.

Pour mettre à jour la calculatrice (ou Lyra), toujours partir du système officiel : RESET
d'abord. Lyra ne se met jamais elle-même en mode de mise à jour, ce qui protège le système
officiel.

## Compiler

```bash
./construire.sh              # calculatrices + simulateur + page d'installation
./construire.sh appareil     # seulement les calculatrices et la page d'installation
./construire.sh simulateur   # seulement le simulateur
```

Le script télécharge le dépôt public github.com/numworks/epsilon à une version fixe dans
`$EPSILON_DIR` (par défaut `~/numworks/epsilon`), y branche Lyra comme module, puis
compile. Tout arrive dans `sortie/` (ignoré par git) :

- `sortie/installer-lyra.html` : la page d'installation (contient les 6 fichiers ci-dessous),
- `sortie/dfu/<modèle>/lyra.A.dfu` et `lyra.B.dfu` : Lyra pour chaque modèle et emplacement,
- `sortie/lyra-simulateur.bin` : Lyra sur ordinateur (Linux).

Il faut sous Debian/Ubuntu :

```bash
sudo apt install build-essential git python3-venv pkg-config imagemagick gcc-arm-none-eabi libnewlib-arm-none-eabi libedit-dev libfreetype6-dev libjpeg-dev libpng-dev libx11-dev libxext-dev
```

Les fichiers `.dfu` annoncent la version 26.4.1 (changer avec `VERSION_OS=25.2.2 ./construire.sh`) ;
la page d'installation la remplace par celle que l'utilisateur tape.

## Organisation

- `src/` : le système. `main.c` (accueil), `calculs.c`, `grapheur.c`, `parametres.c`,
  `app_*.c` (les autres applications), `expr.c` / `num.c` (analyse et calcul exact),
  `layout.c` (affichage 2D), `editor.c`, `widgets.c` (listes, tableaux, repères),
  `proba.c` (lois de probabilité), `work.c` (mémoire des applications), `ui.c` (image en
  mémoire, texte, barre d'état, menus), `plat_ion.cpp` (clavier, écran, batterie, veille,
  stockage).
- `python/` : l'adaptation de MicroPython à Lyra (`lyra_port.c`, `mpconfigport.h`), les
  modules `kandinsky`, `ion` et `time` (`mod_lyra.c`) et les modules écrits en Python
  (`lib/turtle.py`, `lib/matplotlib/pyplot.py`, rangés dans `lyra_pylib.c` par
  `outils/generer_pylib.py`). `construire.sh` télécharge MicroPython à une version fixe dans
  `$MICROPYTHON_DIR` (par défaut `~/micropython`) et prépare ses sources dans
  `python/micropython_embed/` (ignoré par git).
- `src/res_elements.c` : données des éléments, générées par `outils/generer_elements.py`
  à partir du paquet Python `mendeleev` (noms français écrits dans le script).
- `src/res_font.c`, `src/res_icons.c` : générés par `outils/generer_ressources.py` à partir
  de la police et de `ressources/icones/` (icônes 56 × 56 dessinées par
  `outils/dessiner_icones.py`).
- `outils/faire_installeur.py` : fabrique la page d'installation.
- `module.mak` : liste des fichiers compilés.

## Licences

- Police : JetBrains Mono, © 2020 The JetBrains Mono Project Authors, licence SIL Open Font
  License 1.1 (`ressources/LICENCE-JetBrainsMono.txt`). Quelques caractères viennent de
  DejaVu Sans Mono (`ressources/LICENCE-DejaVu.txt`).
- Icônes : dessins originaux de Lyra. L'icône Python reprend le logo du langage Python
  (marque de la Python Software Foundation) pour désigner l'application Python.
- MicroPython : © 2013-2025 Damien P. George et contributeurs, licence MIT ; téléchargé par
  `construire.sh`, sa licence est copiée dans `python/micropython_embed/LICENSE`.
- Données des éléments : paquet `mendeleev` (licence MIT), mis en forme par
  `outils/generer_elements.py`.
- La couche matérielle Ion vient du dépôt numworks/epsilon ; elle n'est pas copiée ici,
  `construire.sh` la télécharge. NumWorks est une marque de NumWorks SAS.
