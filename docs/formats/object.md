# Objet de l'éditeur (`.object`)

Sources : documentation et lecteurs de blender-xray (BSD-2), observation des 446 objets du
SDK 0.4. Code : `extension/src/core/formats/object.cpp`.

Un `.object` est un modèle éditable : sommets, faces, cartes UV, surfaces (matériaux). Les
coordonnées sont dans le repère d'X-Ray, main gauche, Y en haut, en mètres.

## Structure

Le fichier contient un seul chunk `0x7777`, le corps de l'objet. Ses sous-chunks :

| Chunk | Contenu |
|-------|---------|
| `0x0900` | `u16` version : 16 (seule version rencontrée) |
| `0x0903` | `u32` drapeaux de l'objet |
| `0x0905` / `0x0906` / `0x0907` | surfaces, trois versions du format (voir plus bas) |
| `0x0910` | maillages : chunks numérotés 0, 1, 2…, un par maillage |
| `0x0911` | `u32`, date de la bibliothèque |
| `0x0912` | `stringZ`, données utilisateur |
| `0x0913`, `0x0921` | os (objets animés ; pas encore lus) |
| `0x0922` | auteur et dates de création et de modification |
| `0x0925` | `stringZ`, référence de l'objet LOD |

Le SDK 0.4 n'utilise que `0x0907` pour les surfaces.

### Surfaces (`0x0907`)

```
u32 nombre
par surface :
  stringZ nom
  stringZ shader du moteur       ex. def_shaders\def_vertex
  stringZ shader du compilateur  ex. default
  stringZ matériau du jeu        ex. materials\wood
  stringZ texture                ex. trees\trees_bark_a_02, sans extension
  stringZ carte UV               en général « Texture »
  u32     drapeaux               bit 0 : surface visible des deux côtés
  u32     format de sommet
  u32     nombre de textures     1
```

`0x0906` a la même forme sans le matériau du jeu. `0x0905`, plus ancien, donne les textures et
cartes UV après le format de sommet.

## Maillage

| Chunk | Contenu |
|-------|---------|
| `0x1000` | `u16` version : 0x11 |
| `0x1001` | `stringZ` nom |
| `0x1002` | `u8` drapeaux |
| `0x1004` | boîte englobante : deux `vec3` |
| `0x1005` | sommets : `u32` n, puis n × `vec3` |
| `0x1006` | faces : `u32` n, puis n × 3 coins, chaque coin = `u32` sommet, `u32` référence de carte |
| `0x1008` | références de cartes (voir plus bas) |
| `0x1009` | faces de chaque surface (voir plus bas) |
| `0x1010` | options, deux `u32` |
| `0x1012` | cartes de sommets (voir plus bas) |
| `0x1013` | groupes de lissage : un `u32` par face |

### Références de cartes (`0x1008`)

```
u32 nombre de références
par référence :
  u8  nombre d'entrées
  par entrée : u32 indice de carte, u32 indice dans cette carte
```

Chaque coin de face désigne une référence. Ses entrées pointent vers une valeur dans une ou
plusieurs cartes : les UV, et des poids pour les objets animés.

### Faces par surface (`0x1009`)

```
u16 nombre de surfaces
par surface : stringZ nom, u32 n, n × u32 indice de face
```

### Cartes de sommets (`0x1012`)

```
u32 nombre de cartes
par carte :
  stringZ nom
  u8  dimension        2 pour des UV, 1 pour des poids
  u8  par face         si non nul, un tableau d'indices de faces suit
  u8  type             0 : UV, 1 : poids
  u32 n
  n × dimension × f32  valeurs
  n × u32              indice de sommet de chaque valeur
  n × u32              indice de face de chaque valeur (si « par face »)
```

Les UV sont dans la convention de Direct3D : v = 0 en haut de l'image, comme dans Godot. On ne
les retourne donc pas.

## Construction des triangles

Ce que fait Boulon (`build_object_surfaces`) :

- un lot de triangles par surface, tous maillages confondus ;
- l'UV d'un coin est la première entrée de sa référence qui pointe vers une carte UV ;
- normale d'une face : `(b − a) × (c − a)`, pour la face `(a, b, c)` ;
- normale d'un coin : la somme normalisée des normales des faces qui partagent ce sommet et un
  bit de groupe de lissage avec la face. Les valeurs 0 et 0xFFFFFFFF donnent une face non
  lissée. **Interprétation à confirmer** : elle donne un rendu correct sur les objets du SDK,
  mais elle n'a pas encore été comparée à la sortie du compilateur ;
- les coins identiques (même sommet, même UV, même normale) sont fusionnés.
