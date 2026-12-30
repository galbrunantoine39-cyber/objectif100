# Objectif 100

## 1. Fabriquer le mod (gratuit, avec GitHub)

1. Extrais le zip (clic droit → Extraire tout).
2. Crée un compte sur https://github.com, puis un nouveau dépôt (« New repository »), par exemple `objectif100`.
3. Sur la page du dépôt, clique sur « uploading an existing file ».
4. Ouvre le dossier extrait, sélectionne tout (Ctrl+A) et glisse le tout dans la page. Le dossier `.github` doit en faire partie.
5. Clique sur « Commit changes ».
6. Va dans l'onglet « Actions » : « Compiler le mod » tourne pendant quelques minutes.
7. Quand il est vert, clique dessus et télécharge « objectif100 » en bas de la page (Artifacts).

## 2. L'installer (Geode doit déjà être installé)

1. Extrais ce que tu viens de télécharger : tu obtiens `moi.objectif100.geode`.
2. Dans Steam : clic droit sur Geometry Dash → Gérer → Parcourir les fichiers locaux, puis ouvre `geode` et `mods`.
3. Copie le fichier `.geode` dedans et relance le jeu.

## 3. L'utiliser

- Ouvre un niveau qui a des start pos (souvent une copie « startpos » du niveau).
- L'objectif s'affiche en bas à gauche, et le mod te place sur la bonne start pos.
- Menu pause → « Objectif » (en bas à droite) : Retour, Passer, Liste, Reset.
- Dans les réglages du mod, « Mode Blitzkrieg complet » ajoute aussi les morceaux entre les start pos.

## En cas de problème

- **Pas de « Compiler le mod » dans l'onglet Actions** : le dossier `.github` n'est pas passé. Sur GitHub, « Add file » → « Create new file », écris `.github/workflows/compiler.yml` comme nom, colle le contenu de ton fichier `compiler.yml` (ouvre-le avec le Bloc-notes), puis « Commit changes ».
- **Croix rouge dans Actions** : clique dessus, copie les lignes d'erreur et envoie-les dans notre conversation.

À savoir : le code a été vérifié contre les définitions du jeu, mais pas encore compilé pour Windows ni essayé en jeu.
