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

Les spécifications arriveront à partir du jalon J1.
