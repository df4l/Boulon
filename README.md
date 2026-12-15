# Boulon

[![CI](https://github.com/df4l/Boulon/actions/workflows/ci.yml/badge.svg)](https://github.com/df4l/Boulon/actions/workflows/ci.yml)

Éditeur de niveaux pour le moteur X-Ray de *S.T.A.L.K.E.R.: Shadow of Chernobyl*, construit sur
Godot 4 : un Godot standard et une GDExtension en C++, sans fork du moteur.

À terme, Boulon doit remplacer toute la chaîne de création de niveaux : édition des scènes,
« Make Game », compilation de la géométrie et de la lumière, de l'herbe, et du maillage IA,
jusqu'à `all.spawn`.

> Projet non officiel, sans lien avec GSC Game World. Il faut posséder le jeu.

## État

| Jalon | Contenu | État |
|-------|---------|------|
| J0 | Fondations : godot-cpp, build CMake Linux et Windows, extension chargée par Godot 4.7, CI | ✅ |
| J1 | Lecture et affichage : chunks, `.object`, scènes `.level`, niveaux compilés | ✅ |
| J2 | Édition et sauvegarde des scènes, aller-retour octet par octet | à venir |
| J3 | « Make Game » : `level.spawn`, `level.game` | à venir |
| J4 | Remplaçant de `xrLC` : géométrie puis lightmaps | à venir |
| J5 | Remplaçant de `xrDO_Light` : herbe et objets de détail | à venir |
| J6 | Remplaçant de `xrAI` : `level.ai`, graphes, `all.spawn` | à venir |

## Compiler

Il faut CMake 3.25 ou plus récent, Ninja, un compilateur C++17 et Godot 4.7.2.

```sh
git clone --recursive https://github.com/df4l/Boulon.git
cd Boulon

# Linux
cmake --preset linux
cmake --build --preset linux

# Windows, en compilation croisée depuis Linux (MinGW-w64, threads POSIX)
cmake --preset windows-mingw
cmake --build --preset windows-mingw
```

Les bibliothèques sont écrites dans `project/addons/boulon/bin/`. Ouvrez ensuite `project/`
dans Godot 4.7.

Les presets compilent la cible `editor` de godot-cpp en mode Debug.

## Utiliser

Activez l'addon (Projet > Paramètres du projet > Plugins ; il l'est déjà dans `project/`),
puis indiquez les dossiers de données dans Éditeur > Paramètres de l'éditeur > Boulon :

- **Textures** : les dossiers `gamedata/textures` où chercher les `.dds`, dans l'ordre (par
  exemple celui du SDK, puis celui extrait des archives du jeu avec `xrdb`) ;
- **Objets** : le dossier `rawdata/objects` du SDK, où les scènes trouvent leurs objets.

Le menu Projet > Outils propose alors :

- **ouvrir une scène de l'éditeur X-Ray** (`maps/*.level` du SDK) : les objets, lumières,
  halos et autres éléments sont ajoutés à la scène ouverte, à leur place ;
- **ouvrir un niveau compilé** (un dossier qui contient `level` et `level.geom`) : la
  géométrie du niveau, regroupée par shader ;
- **ajouter un objet X-Ray** (`.object`).

Un `.object` copié dans le projet est aussi importé directement comme maillage.

Depuis GDScript, la classe `XRayImporter` fait la même chose (voir
`extension/src/godot/xray_importer.hpp`).

Les noms de fichiers des données (textures, objets) sont retrouvés sans tenir compte de la
casse, comme sous Windows. La transparence des matériaux est déduite du nom du shader, en
attendant la lecture des shaders du jeu.

### Outils en ligne de commande

Compilés avec le reste, dans `build/<preset>/cli/` :

```sh
boulon-info object rawdata/objects/trees/new_trees/trees_topol_1_01.object
boulon-info scene  maps/mp_atp.level
boulon-info level  gamedata/levels/l01_escape
boulon-dump        fichier [profondeur] [octets]   # arbre des chunks d'un fichier
```

## Tester

```sh
ctest --preset linux                                   # tests unitaires, sans Godot
GODOT=/chemin/vers/godot scripts/run-godot-tests.sh    # charge l'extension dans Godot
```

Les tests unitaires et les tests Godot utilisent de petits fichiers synthétiques. Pour tester
aussi sur les vrais fichiers, que chacun extrait chez soi, définissez :

```sh
export BOULON_SDK=/chemin/sdk/level_editor        # contient maps/ et rawdata/objects/
export BOULON_GAMEDATA=/chemin/gamedata           # extrait des archives du jeu (levels/, textures/)
build/linux/tests/local/boulon-data-tests         # tous les objets, scènes et niveaux trouvés
GODOT=… scripts/run-godot-tests.sh                # ajoute mp_atp et l01_escape dans Godot
```

Sans ces variables, ces tests sont ignorés (c'est le cas en CI). Pour un contrôle visuel,
`project/tests/render_preview.gd` rend un fichier dans une image PNG (voir son en-tête).

Le CI (GitHub Actions) compile pour Linux, compile pour Windows avec MinGW, puis lance les
deux séries de tests sous Linux et sous Windows avec Godot 4.7.2, dont l'archive est vérifiée
par SHA-512.

## Organisation

```
extension/src/core/    code sans dépendance à Godot : io/ (chunks, LZHUF), formats/ (lecteurs)
extension/src/godot/   liaison avec Godot (classes exposées à GDScript)
cli/                   outils en ligne de commande, sans Godot
project/               projet Godot de développement ; l'addon est dans addons/boulon/
tests/unit/            tests unitaires de core, sur des fichiers synthétiques
tests/local/           tests sur les fichiers du SDK et du jeu fournis localement
docs/formats/          spécifications des formats X-Ray, rédigées par nous
cmake/toolchains/      fichiers de chaîne de compilation (MinGW-w64)
godot-cpp/             sous-module, version 10.0.1-stable (API Godot 4.7)
```

X-Ray utilise un repère main gauche, Godot un repère main droite, tous deux avec Y en haut. La
conversion (inversion de l'axe Z) est écrite une seule fois, dans `extension/src/core/coords.hpp`.

## Règles du dépôt

- Le dépôt ne contient que du code original.
- Aucun fichier du jeu ou du SDK (archives `.db`, modèles, textures, scènes) n'est versionné.
  Les tests qui en ont besoin lisent des fichiers fournis localement.
- Les formats sont documentés dans `docs/formats/`, avec nos propres mots.

## Licence

MIT, voir [LICENSE](LICENSE). godot-cpp est sous licence MIT.
