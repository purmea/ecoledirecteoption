
## Démo dans Claude (à faire après chaque modification, sans redemander)
- Toute modif va dans la vraie version ET dans la démo.
- Après chaque modif poussée : `scripts/demo-artifact.sh <dossier scratchpad>/app`, puis republier ce dossier
  sur l'artifact existant https://claude.ai/artifact/Qmg6JPb2mCgtHrBe2QtdbK (Artifact publish avec `url`, `root` = ce dossier,
  `files` = assets/index-*.js, assets/index-*.css, polices woff2 latin, icônes ; mettre à null les anciens index-*).
- Ne jamais créer un nouvel artifact pour la démo : toujours la même URL.
