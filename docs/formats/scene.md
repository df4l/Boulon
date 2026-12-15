# Scène de l'éditeur (`.level` et `.part`)

Sources : observation des scènes `mp_atp` et `mp_atp_test` du SDK 0.4 ; la convention des
rotations est vérifiée sur le niveau compilé correspondant du jeu. Code :
`extension/src/core/formats/scene.cpp`.

Une scène du Level Editor (SDK 0.4) se compose :

- d'un fichier `maps/<nom>.level` : version, options, caméra ;
- d'un dossier `maps/<nom>/` avec un fichier `.part` par outil (`scene_object.part`,
  `light.part`…). Les `.~part` sont les sauvegardes précédentes de l'éditeur.

Les coordonnées sont dans le repère d'X-Ray, main gauche, Y en haut.

## Le fichier `.level`

| Chunk | Contenu |
|-------|---------|
| `0x9DF3` | `u32` version : 5 |
| `0x7711` | options du niveau (sous-chunks ci-dessous) |
| `0x7000` | GUID de la scène, 16 octets |
| `0x7777` | auteur (`stringZ`) et date (`u32`) |
| `0x7709` | caméra : position (`vec3`), rotation (`vec3`) |
| `0x7710` | `u32` n puis n × `stringZ` : liste d'objets d'accroche (snap) |

Options (`0x7711`) : `0x7801` version (`u32`, 8), `0x7802` nom du niveau (`stringZ`, ex.
`testers_mp_atp`, le nom du dossier du niveau compilé), `0x7803` texte de configuration propre
au niveau, `0x7849` et `0x7850` paramètres de compilation (non lus pour l'instant).

## Les fichiers `.part`

```
0x7000           GUID de la scène (le même que dans le .level)
0x8000 + classe  bloc de l'outil :
  0x7777         auteur et date
  0x0002         u32 nombre d'éléments
  0x0003         éléments : chunks numérotés 0, 1, 2…
    0x7703       u32 classe de l'élément
    0x7777       corps de l'élément
  autres chunks  réglages propres à l'outil
```

Classes :

| Classe | Fichier | Contenu |
|--------|---------|---------|
| 0 | `group.part` | groupes |
| 1 | `glow.part` | halos lumineux |
| 2 | `scene_object.part` | objets statiques (références vers des `.object`) |
| 3 | `light.part` | lumières |
| 4 | `shape.part` | formes (zones) |
| 5 | `sound_src.part` | sources sonores |
| 6 | `spawn.part` | éléments de spawn |
| 7 | `way.part` | chemins |
| 8 | `sector.part` | secteurs |
| 9 | `portal.part` | portails |
| 10 | `sound_env.part` | environnements sonores |
| 11 | `ps.part` | systèmes de particules |
| 12 | `detail_object.part` | herbe et objets de détail |
| 13 | `ai_map.part` | grille IA |
| 14 | `wallmark.part` | traces sur les surfaces |

Les classes 12, 13 et 14 n'ont pas de liste d'éléments : leur bloc a son propre format, qui
sera décrit quand Boulon le lira.

## Corps d'un élément

Tous les éléments commencent par :

| Chunk | Contenu |
|-------|---------|
| `0xF906` | `u32` drapeaux |
| `0xF907` | `stringZ` nom, unique dans la scène |
| `0xF903` | position (`vec3`), rotation (`vec3`, radians), échelle (`vec3`) |

Puis viennent les chunks propres à chaque classe. Ceux que lit Boulon :

- **Objet de scène** : `0x0900` version (`u16`, 0x11) ; `0x0902` référence : `u32` date du
  fichier de l'objet, `u32` réservé, `stringZ` chemin de l'objet dans `rawdata/objects`, sans
  extension ; `0x0905` drapeaux.
- **Groupe** : `0x0005` membres : `u32` n puis n × `stringZ`, les noms d'autres éléments de la
  scène (qui restent enregistrés dans leur propre `.part`) ; `0x0004` référence du groupe.
- **Lumière** : `0xB411` version (`u16`) ; `0xB442` paramètres : `u32` type (1 ponctuelle,
  2 projecteur, 3 directionnelle), couleur (4 × `f32`), luminosité (`f32`), portée (`f32`),
  atténuation (3 × `f32`), ouverture du cône (`f32`, radians, angle total), puis un `f32`
  non identifié.
- **Halo** : `0xC413` rayon (`f32`), `0xC414` shader (`stringZ`), `0xC415` texture
  (`stringZ`).

## Transformation d'un élément

Un point local `p` devient `R · (échelle ⊙ p) + position`, où `R` est la rotation définie par
les angles enregistrés `(x, y, z)` :

- cap `h = y`, tangage `p = x`, roulis `b = z` ;
- avec `s` et `c` les sinus et cosinus de chaque angle, les lignes de la matrice, images des
  axes locaux X, Y, Z, sont :

```
i = ( ch·cb − sp·sh·sb,   −cp·sb,   sp·ch·sb + sh·cb )
j = ( sp·sh·cb + ch·sb,    cp·cb,   sh·sb − sp·ch·cb )
k = ( −cp·sh,              sp,      cp·ch            )
```

Vérification : sur `mp_atp`, les 244 arbres de la scène qui se retrouvent dans le niveau
compilé `testers_mp_atp` ont exactement la matrice que donne cette formule (test
`rotations_scene_contre_niveau_compile`). La variante avec les angles opposés est fausse
pour tous.
