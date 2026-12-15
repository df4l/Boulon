# Spécifications des formats X-Ray

Ce dossier décrit, avec nos propres mots, les formats de fichiers du moteur X-Ray que Boulon
lit et écrit : `.object`, scène `.level`, `.ogf`, `level`, `level.geom`, `level.cform`,
`level.spawn`, `level.ai`, etc.

Règles :

- on décrit la structure (chunks, champs, types, tailles, versions) et le comportement
  attendu, jamais en recopiant du code ;
- on n'inclut aucun extrait de code décompilé ni aucun fichier de GSC ;
- on cite la source de chaque information : blender-xray, observation de fichiers, analyse
  d'un binaire.

## Spécifications

| Fichier | Format |
|---------|--------|
| [chunks.md](chunks.md) | structure en chunks commune à tous les fichiers, compression LZHUF |
| [object.md](object.md) | objets de l'éditeur (`.object`) |
| [scene.md](scene.md) | scènes de l'éditeur (`.level` et `.part`), transformation des objets |
| [level.md](level.md) | niveaux compilés (`level`, `level.geom`), visuels OGF |
