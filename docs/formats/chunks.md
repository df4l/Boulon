# Chunks et compression LZHUF

Sources : lecteurs de fichiers du moteur 1.0007rc1 (`xrCore`), observation des fichiers du
SDK 0.4 et du jeu. Code : `extension/src/core/io/`.

## Types de base

Toutes les valeurs sont petit-boutistes.

| Notation | Taille | Contenu |
|----------|--------|---------|
| `u8`, `u16`, `u32` | 1, 2, 4 | entiers non signés |
| `s16` | 2 | entier signé |
| `f32` | 4 | flottant IEEE 754 |
| `vec3` | 12 | trois `f32` : x, y, z |
| `stringZ` | variable | octets terminés par un zéro, encodage Windows-1251 |

Les chemins écrits dans les fichiers utilisent `\` comme séparateur, et leur casse ne
correspond pas forcément à celle des fichiers sur le disque.

## Chunks

Un fichier, ou le contenu d'un chunk, est une suite de chunks :

```
u32  identifiant   bit 31 : données compressées (LZHUF)
u32  taille        en octets, sans cet en-tête de 8 octets
...  données
```

- Un chunk peut contenir d'autres chunks. Rien dans le format ne le signale : c'est le lecteur
  qui sait ce qu'il attend.
- Pour trouver un chunk, le moteur parcourt la suite et prend le premier dont l'identifiant
  (sans le bit 31) correspond. Un chunk de taille nulle est traité comme absent.
- Les listes d'éléments s'écrivent souvent comme des chunks numérotés 0, 1, 2… dans un chunk
  parent.
- Boulon tolère un dernier chunk dont la taille annoncée dépasse la fin des données : il le
  tronque à ce qui reste.

## Compression

Quand le bit 31 de l'identifiant est mis, les données du chunk commencent par un `u32`, la
taille une fois décompressée, suivi d'un flux de bits. Ce flux est lu bit à bit, en commençant
par le bit de poids fort de chaque octet.

L'algorithme est une variante de LZHUF (LZSS combiné à un codage de Huffman adaptatif) :

- **Fenêtre** : 4096 octets, remplie d'espaces (0x20) au départ. L'écriture commence à la
  position 4096 − 60.
- **Symboles** : 314 valeurs. 0 à 255 sont des octets littéraux. 256 à 313 sont des
  répétitions de 3 à 60 octets (longueur = symbole − 253).
- **Arbre de Huffman adaptatif** : 627 nœuds, rangés par poids croissant. Les deux enfants d'un
  nœud occupent deux places voisines (gauche à une place paire), et le bit d'un nœud est la
  parité de sa place. Au départ, chaque symbole pèse 1 et les feuilles sont appariées dans
  l'ordre. Après chaque symbole, les poids de la feuille et de ses ancêtres augmentent de 1.
  Chaque fois qu'un nœud devient plus lourd que son voisin, il est échangé avec le dernier nœud
  plus léger que lui. Quand le poids de la racine atteint 0x4000, tous les poids sont divisés
  par deux (arrondi supérieur) et l'arbre est reconstruit.
- **Distance d'une répétition** : 12 bits, écrits juste après le symbole. Les 6 bits de poids
  fort sont codés par un code préfixe fixe et canonique : 1 code de 3 bits, 3 de 4 bits, 8 de
  5 bits, 12 de 6 bits, 24 de 7 bits et 16 de 8 bits, attribués dans l'ordre des valeurs. Les
  6 bits de poids faible suivent tels quels. La répétition commence à `position courante −
  distance − 1` dans la fenêtre.

Le décodeur s'arrête dès que la taille annoncée est atteinte. Notre encodeur produit des flux
que l'algorithme de référence relit à l'identique, et inversement. C'est vérifié par un vecteur
de test dans `tests/unit/test_io.cpp`. Il cherche les répétitions autrement, donc sa sortie
n'est pas identique octet par octet à celle des outils de GSC.

Dans les fichiers lus jusqu'ici (objets et scènes du SDK, niveaux compilés), aucun chunk n'est
compressé. Les tables des archives `.db` le sont.
