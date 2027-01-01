# Objectif 100 (version 2)

## 1. Mettre ton GitHub à jour

1. Extrais le zip (clic droit → Extraire tout) et ouvre le dossier.
2. Sur la page de ton dépôt `objectif100` : « Add file » → « Upload files ».
3. Dans le dossier, sélectionne tout (Ctrl+A) et glisse le tout dans la page. Le dossier `src` doit y être.
4. Clique sur « Commit changes ».
5. Onglet « Actions » : la compilation repart toute seule. Attends qu'elle soit verte.
6. Clique dessus et télécharge « objectif100 » en bas de la page (Artifacts).

## 2. Remplacer l'ancien mod

1. Ferme Geometry Dash.
2. Extrais ce que tu viens de télécharger : tu obtiens `moi.objectif100.geode`.
3. Dans Steam : clic droit sur Geometry Dash → Gérer → Parcourir les fichiers locaux, puis `geode` et `mods`.
4. Copie le fichier dedans, accepte de remplacer l'ancien, et relance le jeu.

La progression de la version 1 n'est pas reprise.

## 3. L'utiliser

- Ouvre un niveau qui a des start pos (souvent une copie « startpos »).
- Change de start pos avec le sélecteur du jeu, ou avec le bouton ▶ d'un run dans la fenêtre du mod (aussi pour repartir de 0 %).
- Menu pause → « Etapes » (en bas à droite) : les runs, les cases à cocher, un bouton pour aller sur la start pos d'un run, et Reset.
- Un essai compte quand tu meurs ou quand tu finis le niveau, pas si tu relances ou quittes à la main.
- Réglages du mod : changer de start pos tout seul (désactivé au départ), ne pas compter le practice, texte en jeu.

## Ce qui n'y est pas, par rapport au vrai Blitzkrieg

Les profils (choisir les start pos à garder, partager la progression entre la copie startpos et le niveau d'origine), les graphiques, le journal des sessions, les objectifs du jour, les sauvegardes de secours, les messages Discord, la barre de progression dans le menu pause, la détection du noclip et du speedhack.

Le vrai Blitzkrieg est gratuit : https://github.com/ZhulinskiiDanil/blitzkrieg/releases/tag/v2.4.3 (il a aussi besoin des mods « Node IDs » et « Level ID API »).

## En cas de problème

- **Croix rouge dans Actions** : clique dessus, copie les lignes d'erreur et envoie-les dans notre conversation.
- **Les pourcentages ne collent pas avec ceux du jeu** : envoie une capture d'écran.

À savoir : cette version a été vérifiée contre les définitions du jeu et sa logique testée à part, mais elle n'a pas encore été compilée pour Windows ni essayée en jeu.
