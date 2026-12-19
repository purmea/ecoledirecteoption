# Lyra pour NumWorks

Lyra en version **application externe** pour la calculatrice NumWorks (fichier `.nwa`).
Elle s'installe à côté du système officiel, qui reste intact : on la lance depuis l'écran
d'accueil de la calculatrice, et la touche Maison ramène au système NumWorks.

Ce n'est pas un produit NumWorks. Comme toutes les applications externes, Lyra est
désactivée automatiquement quand le mode examen est activé.

## Contenu

- **Calculs** : résultats exacts (fractions, racines, multiples de π) et valeur décimale,
  affichage en 2D, historique (↑/↓ pour reprendre un calcul, OK pour l'insérer),
  boîte à outils (abs, racine n-ième, factorielle, partie entière, arrondi,
  combinaisons, arrangements, pgcd, ppcm…), `ans`.
- **Grapheur** : 4 fonctions f, g, h, p ; onglets Expressions / Graphique / Tableau ;
  curseur, zoom (+/−), zoom automatique, repère orthonormé, réglage de la fenêtre,
  aller à x, zéro suivant, extremum suivant ; tableau de valeurs (début et pas réglables).
- **Paramètres** : unité d'angle (radians ou degrés), format du résultat
  (exact et décimal, ou décimal seul).

Limites : les données (historique, fonctions, réglages) sont perdues quand on quitte
l'application, car les applications externes n'ont pas de stockage permanent. Il n'y a pas
d'indicateur de batterie (l'API des applications externes ne le donne pas).

## Installer sur la calculatrice

1. Sur un ordinateur, ouvrir https://my.numworks.com/apps avec Chrome ou Edge.
2. Brancher la calculatrice en USB.
3. Choisir le fichier `lyra.nwa` et lancer l'installation.

## Compiler

Il faut `arm-none-eabi-gcc` (avec newlib), Node.js et `npx`
(le Makefile télécharge `nwlink@1.0.0`).

```bash
make          # output/lyra.nwa pour la calculatrice
make check    # vérifie l'édition de liens (output/lyra.bin)
make sim      # output/lyra.nwb pour le simulateur NumWorks
```

Simulateur : `epsilon.bin --nwb output/lyra.nwb` (simulateur compilé depuis le dépôt
github.com/numworks/epsilon avec `make PLATFORM=simulator`).

Le Makefile reprend celui de l'application d'exemple de NumWorks
(epsilon-sample-app-c, licence BSD).
