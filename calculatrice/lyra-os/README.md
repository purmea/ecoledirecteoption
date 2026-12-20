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

| Application   | État |
|---------------|------|
| Calculs       | résultats exacts (fractions, racines, multiples de π) et valeur décimale, affichage en 2D, historique, boîte à outils, `ans` |
| Grapheur      | 4 fonctions ; onglets Expressions / Graphique / Tableau ; curseur, zoom, zoom automatique, repère orthonormé, fenêtre, aller à x, zéros, extremums ; tableau de valeurs |
| Paramètres    | unité d'angle, format du résultat, luminosité, à propos |
| Python, Statistiques, Probabilités, Inférence, Équations, Suites, Régressions, Éléments, Finance | présentes sur l'écran d'accueil, écran « arrive dans une prochaine version » |

Le reste du système : écran d'accueil 4 × 3, barre d'état avec batterie (et charge),
touche Maison pour revenir à l'accueil, touche On/Off pour éteindre, baisse de la
luminosité après 45 s et mise en veille après 5 min sans touche (pas quand la calculatrice
est branchée). L'écran est dessiné en mémoire puis envoyé d'un seul coup, sans effet de
balayage.

Limites actuelles : l'historique, les fonctions et les réglages ne sont pas encore gardés
après une extinction complète ou un RESET.

## Installer

Il faut la page `installer-lyra.html` (créée par `construire.sh`, voir plus bas).

1. Sur la calculatrice, vérifier la version du système officiel (Paramètres > À propos).
   Elle doit être **exactement** celle indiquée sur la page d'installation (26.1.0 pour
   l'instant). Sinon, mettre à jour la calculatrice sur my.numworks.com, ou recompiler
   Lyra pour sa version.
2. Ouvrir `installer-lyra.html` avec Google Chrome ou Microsoft Edge sur un ordinateur
   (WebUSB n'existe pas dans Firefox ni Safari). Fermer les onglets my.numworks.com.
3. Brancher la calculatrice en USB, cliquer sur « Installer Lyra » et choisir la
   calculatrice. La page reconnaît le modèle (n0110, n0115 ou n0120) et l'emplacement libre,
   écrit Lyra puis la lance.
4. La calculatrice affiche l'avertissement « UNOFFICIAL SOFTWARE » de NumWorks : appuyer
   sur une touche pour démarrer Lyra.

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

La version du système officiel exigée par la calculatrice est celle de la version
d'Epsilon choisie dans `construire.sh` (variable `COMMIT`).

## Organisation

- `src/` : le système. `main.c` (accueil), `calculs.c`, `grapheur.c`, `parametres.c`,
  `expr.c` / `num.c` (analyse et calcul exact), `layout.c` (affichage 2D), `editor.c`,
  `ui.c` (image en mémoire, texte, barre d'état), `plat_ion.cpp` (clavier, écran,
  batterie, veille).
- `src/res_font.c`, `src/res_icons.c` : générés par `outils/generer_ressources.py` à partir
  de la police et de `ressources/icones/`.
- `outils/faire_installeur.py` : fabrique la page d'installation.
- `module.mak` : liste des fichiers compilés.

## Licences

- Police : JetBrains Mono, © 2020 The JetBrains Mono Project Authors, licence SIL Open Font
  License 1.1 (`ressources/LICENCE-JetBrainsMono.txt`). Quelques caractères viennent de
  DejaVu Sans Mono (`ressources/LICENCE-DejaVu.txt`).
- Icônes : dessins originaux de Lyra.
- La couche matérielle Ion vient du dépôt numworks/epsilon ; elle n'est pas copiée ici,
  `construire.sh` la télécharge. NumWorks est une marque de NumWorks SAS.
