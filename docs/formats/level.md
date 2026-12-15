# Niveau compilé (`level`, `level.geom`)

Sources : chargeurs du moteur 1.0007rc1 (rendu R1 et R2), shaders du jeu (décodage des
sommets), observation des 30 niveaux du jeu et du niveau compilé du SDK. Code :
`extension/src/core/formats/level.cpp`.

Le compilateur `xrLC` produit, dans `gamedata/levels/<nom>/`, entre autres :

- `level` : shaders, visuels (la géométrie statique découpée en morceaux), portails,
  lumières, halos, secteurs ;
- `level.geom` : les tampons de sommets et d'indices dans lesquels pointent les visuels.

Boulon lit pour l'instant de quoi afficher la géométrie. Les coordonnées sont dans le repère
d'X-Ray, en coordonnées du monde (sauf les arbres, voir plus bas).

## `level`

| Chunk | Contenu |
|-------|---------|
| 1 | en-tête : `u16` version de xrLC (14 pour Shadow of Chernobyl), `u16` qualité |
| 2 | shaders |
| 3 | visuels : chunks numérotés 0, 1, 2…, chacun au format OGF |
| 4 | portails |
| 6 | lumières dynamiques |
| 7 | halos |
| 8 | secteurs |

### Shaders (chunk 2)

```
u32 n
n × stringZ   « shader/texture1,texture2,… » ; le premier est vide (réservé)
```

Exemple : `def_shaders\def_trans/trees\trees_fuflo,lmap#1_1,lmap#1_2`. La première texture
est la texture de base. Les suivantes sont les cartes de lumière éventuelles, stockées dans
le dossier du niveau.

## `level.geom`

| Chunk | Contenu |
|-------|---------|
| 1 | en-tête, comme dans `level` |
| 9 | tampons de sommets |
| 10 | tampons d'indices |
| 11 | fenêtres glissantes (niveaux de détail des arbres progressifs) |

### Tampons de sommets (chunk 9)

```
u32 nombre de tampons
par tampon :
  déclaration : éléments de 8 octets, jusqu'à l'élément de fin (flux = 0xFF)
    u16 flux, u16 décalage, u8 type, u8 méthode, u8 usage, u8 indice d'usage
  u32 nombre de sommets
  sommets : nombre × taille d'un sommet (fin du dernier élément)
```

C'est la déclaration de sommets de Direct3D 9. Types rencontrés : 1 `FLOAT2`, 2 `FLOAT3`,
4 `D3DCOLOR` (4 octets dans l'ordre B, G, R, A), 6 `SHORT2`, 7 `SHORT4`. Usages : 0 position,
3 normale, 5 coordonnées de texture, 6 tangente, 7 binormale, 10 couleur.

Les 30 niveaux du jeu n'utilisent que trois formats :

| Format | Champs (décalage : usage / type) | Utilisé par |
|--------|----------------------------------|-------------|
| statique avec carte de lumière | 0 position / FLOAT3, 12 normale, 16 tangente, 20 binormale / D3DCOLOR, 24 UV / SHORT2, 28 UV de la carte de lumière / SHORT2 | la plupart des surfaces |
| statique avec couleur | 0 position, 12 normale, 16 tangente, 20 binormale, 24 couleur / D3DCOLOR, 28 UV / SHORT2 | surfaces éclairées par sommet |
| arbre | 0 position, 12 normale, 16 tangente, 20 binormale / D3DCOLOR, 24 UV / SHORT4 | arbres |

Décodage :

- **Normale** (D3DCOLOR) : `(R, G, B) / 255 × 2 − 1`. L'octet A sert à l'occlusion.
- **UV statiques** (SHORT2) : `(entier + correction) × 32 / 32768`, soit `/ 1024`. La
  correction, entre 0 et 1, est l'octet A de la tangente (pour u) et de la binormale (pour v),
  divisé par 255.
- **UV de carte de lumière** (SHORT2) : `entier / 32768`.
- **UV d'arbre** (SHORT4) : les deux premières composantes `× 16 / 32768`, soit `/ 2048`.

### Tampons d'indices (chunk 10)

```
u32 nombre de tampons
par tampon : u32 n, n × u16
```

### Fenêtres glissantes (chunk 11)

```
u32 nombre d'éléments
par élément : 16 octets réservés, u32 n, n × fenêtre
fenêtre : u32 premier indice, u16 nombre de triangles, u16 nombre de sommets
```

La fenêtre 0 est le niveau de détail le plus fin.

## Visuels (format OGF)

Chaque visuel est une suite de chunks :

| Chunk | Contenu |
|-------|---------|
| 1 | en-tête : `u8` version (4), `u8` type, `u16` shader, boîte (2 × `vec3`), sphère (`vec3`, `f32`) |
| 6 | fenêtres glissantes propres au visuel, même forme qu'un élément du chunk 11 |
| 7, 8 | anciens conteneurs de sommets et d'indices : `u32` tampon, `u32` début, `u32` nombre |
| 10 | enfants : `u32` n, n × `u32` indice de visuel |
| 12 | arbre : matrice 4 × 4 (16 × `f32`, ligne par ligne, translation dans la 4ᵉ ligne), puis couleurs |
| 20 | arbre progressif : `u32` indice dans les fenêtres glissantes de `level.geom` |
| 21 | géométrie : `u32` tampon de sommets, `u32` premier sommet, `u32` nombre de sommets, `u32` tampon d'indices, `u32` premier indice, `u32` nombre d'indices |

Types de visuels dans les niveaux : 0 normal, 1 hiérarchie, 2 progressif, 6 LOD (hiérarchie
avec une image de remplacement pour le lointain), 7 arbre, 11 arbre progressif.

Un triangle se lit dans le tampon d'indices, à partir du premier indice, et chaque indice est
relatif au premier sommet du visuel. Pour un visuel progressif, on prend la fenêtre 0 :
indices à partir de `premier indice + décalage de la fenêtre`, `3 × triangles` indices.

Les sommets d'un arbre sont dans son repère local : on leur applique la matrice du chunk 12.
Les autres visuels sont en coordonnées du monde.

Boulon affiche tous les visuels qui ont une géométrie (types 0, 2, 7 et 11) et ignore les
hiérarchies et les LOD, qui ne font que regrouper ces mêmes visuels. Les triangles sont
regroupés par shader.
