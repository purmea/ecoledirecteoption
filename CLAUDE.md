
## Démo dans Claude (à faire après chaque modification, sans redemander)
- Toute modif va dans la vraie version ET dans la démo.
- Après chaque modif poussée : `scripts/demo-artifact.sh <dossier scratchpad>/app`, puis republier ce dossier
  sur l'artifact existant https://claude.ai/artifact/Qmg6JPb2mCgtHrBe2QtdbK (Artifact publish avec `url`, `root` = ce dossier,
  `files` = assets/index-*.js, assets/index-*.css, polices woff2 latin, icônes ; mettre à null les anciens index-*).
- Ne jamais créer un nouvel artifact pour la démo : toujours la même URL.

## APK Android (à faire après chaque modification, sans redemander)
- Après chaque modif poussée (en plus de la démo) : recompiler l'APK et l'envoyer à l'utilisateur (SendUserFile).
- Commandes : `npm run build && npx cap sync android && cd android && echo "sdk.dir=/opt/android-sdk" > local.properties && ./gradlew assembleDebug -q`
  puis copier `android/app/build/outputs/apk/debug/app-debug.apk` vers `ED-Option.apk` (ignoré par git) et l'envoyer.
- Si `/opt/android-sdk` manque (nouveau conteneur) : installer les command-line tools depuis dl.google.com
  (`commandlinetools-linux-11076708_latest.zip` dans `/opt/android-sdk/cmdline-tools/latest`), puis
  `sdkmanager --sdk_root=/opt/android-sdk "platform-tools" "platforms;android-35" "build-tools;35.0.0" "build-tools;34.0.0"`.
