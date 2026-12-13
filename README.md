<div align="center">

<img src="assets/nid.png" alt="Icône de Nid" width="128" />

# Nid

**Chaque fenêtre à sa place.**

Un petit utilitaire natif pour Windows : choisissez sur quel écran vont vos fenêtres, rangez-les en mosaïque en un clic, et ne perdez plus jamais une fenêtre sur un écran que vous ne voyez pas.

![Version](https://img.shields.io/badge/version-1.0.0-648cff)
![Windows](https://img.shields.io/badge/Windows-10%20%2F%2011%20x64-0078D4)
![C++](https://img.shields.io/badge/C%2B%2B-20-00599C)
![Licence](https://img.shields.io/badge/licence-MIT-38a169)

<br />

[![Télécharger Nid pour Windows](https://img.shields.io/badge/T%C3%A9l%C3%A9charger-Nid%201.0.0%20pour%20Windows-2D68DC?style=for-the-badge&logo=windows&logoColor=white)](https://github.com/Masafir/Nid/releases/download/v1.0.0/Nid-1.0.0-Setup.exe)

<sub>Installateur, 2,2 Mo · [Version portable (zip)](https://github.com/Masafir/Nid/releases/download/v1.0.0/Nid-1.0.0-x64.zip) · [Toutes les versions](https://github.com/Masafir/Nid/releases)</sub>

</div>

---

## Pourquoi Nid ?

Un écran partagé avec un autre ordinateur pose un problème bien connu. Windows croit que l'écran est toujours disponible alors qu'il affiche l'autre machine. Les fenêtres et les boîtes de dialogue s'y ouvrent donc, et on ne peut plus les voir ni les rapatrier.

Nid règle ce problème de deux façons :

- **Un écran peut être « masqué ».** Tout ce qui s'y ouvre ou y atterrit revient aussitôt sur l'écran principal, sans voler le focus.
- **Une interface montre vos écrans et vos fenêtres.** Elle s'ouvre toujours sur l'écran principal. Vous choisissez où placer chaque fenêtre en quelques clics.

L'exécutable fait environ 330 Ko : C++20, Win32, Direct2D et les miniatures DWM de Windows. Il ne dépend d'aucun runtime .NET, Electron ou navigateur. En arrière-plan, Nid occupe environ 2 Mo de mémoire privée.

## Installer

Téléchargez **`Nid-1.0.0-Setup.exe`** depuis la page [Releases](https://github.com/Masafir/Nid/releases) et lancez-le. L'installation se fait dans votre compte Windows, sans droits administrateur. Elle ajoute Nid au menu Démarrer et propose de le lancer à l'ouverture de session, dans la zone de notification. On désinstalle Nid depuis Paramètres > Applications.

Vous préférez une version portable ? Prenez `Nid-1.0.0-x64.zip`, décompressez-le et lancez `Nid.exe`.

## Ce que vous pouvez faire

- **Voir vos écrans dessinés à l'échelle**, avec la position de chaque fenêtre, et **toutes vos fenêtres en aperçu en direct**.
- **Envoyer des fenêtres vers un écran.** Cliquez sur les fenêtres pour les choisir, puis sur un écran ; ou glissez une fenêtre directement sur un écran.
- **Choisir la disposition :**
  - **Mosaïque** : l'écran est partagé. Deux fenêtres font deux moitiés, trois font trois colonnes, quatre font quatre carrés ; au-delà, Nid fait une grille. Les fenêtres sont placées dans l'ordre où vous les avez choisies.
  - **Plein écran** : chaque fenêtre est agrandie sur l'écran choisi. On passe de l'une à l'autre avec `Alt+Tab`.
  - **Garder la taille** : la fenêtre est simplement centrée sur l'écran choisi.
- **Organiser un écran d'un clic** : le bouton **Mosaïque** de chaque écran range toutes les fenêtres qui s'y trouvent.
- **Masquer un écran** quand il sert à un autre ordinateur. Ses fenêtres reviennent sur l'écran principal, y compris celles qui sont agrandies ou réduites.
- **Tout rapatrier** sur l'écran principal en un clic ou avec un raccourci.

## Raccourcis

Les raccourcis fonctionnent partout, même quand l'interface de Nid est fermée.

| Raccourci | Action |
| :--- | :--- |
| `Ctrl+Alt+N` | Ouvrir Nid (sur l'écran principal) |
| `Ctrl+Alt+H` | Masquer les écrans secondaires, ou les réafficher |
| `Ctrl+Alt+R` | Rapatrier toutes les fenêtres sur l'écran principal |

Dans la fenêtre de Nid :

| Geste | Action |
| :--- | :--- |
| Clic sur une fenêtre | La choisir, ou annuler ce choix |
| Glisser une fenêtre sur un écran | L'y envoyer, avec toute la sélection si elle était choisie |
| Double-clic | Afficher cette fenêtre |
| Clic droit | Menu : envoyer vers un écran, afficher, réduire |
| `Ctrl+A` | Tout choisir |
| `Échap` | Effacer la sélection, puis fermer l'interface |

## Au quotidien

1. Lancez `Nid.exe`.
2. Fermer la fenêtre ne quitte pas Nid : il reste dans la zone de notification. L'icône donne accès au masquage de chaque écran, au rapatriement et au lancement à l'ouverture de session.
3. Quand vous basculez l'écran secondaire sur l'autre ordinateur, appuyez sur `Ctrl+Alt+H`. Au retour, appuyez de nouveau sur `Ctrl+Alt+H`.

Le masquage est conservé d'un démarrage à l'autre. Si un écran est débranché, Nid l'oublie le temps de son absence ; dans tous les cas, au moins un écran reste visible.

## Compiler

Prérequis : Visual Studio Build Tools 2022 ou plus récent, avec le composant C++ Desktop, CMake et le Windows SDK.

```powershell
.\build.ps1
```

L'exécutable est produit dans `dist\Nid.exe`, avec le runtime MSVC lié statiquement (`/MT`). Pour produire l'installateur et l'archive portable dans `dist\`, lancez `.\packaging\build-release.ps1`. Il faut [Inno Setup 6](https://jrsoftware.org/isinfo.php). L'icône se régénère avec `python tools\make_icon.py` (Pillow requis). Les réglages sont stockés dans `%APPDATA%\Nid\settings.ini`.

| Modification | Fichier |
| :--- | :--- |
| Écrans, noms et identifiants stables | `src/core/monitors.cpp` |
| Liste des fenêtres, déplacement, agrandissement | `src/core/window_ops.cpp` |
| Découpage de la mosaïque | `src/core/layout.cpp` |
| Protection des écrans masqués | `src/core/guard.cpp` |
| Réglages et lancement à l'ouverture de session | `src/core/settings.cpp` |
| Dessin et mise en page | `src/ui/render.cpp` |
| Messages, actions, raccourcis globaux | `src/ui/window.cpp` |
| Zone de notification et menu | `src/ui/tray.cpp` |

## Limites actuelles

- **Windows ne sait pas que l'écran affiche un autre ordinateur** : le masquage se fait à la main, d'un raccourci. Une détection automatique de l'entrée active de l'écran (DDC/CI) est envisagée, mais elle dépend du modèle d'écran.
- **Fenêtres lancées en administrateur** : Windows interdit à une application normale de les déplacer. Nid les signale par un bouclier rouge. Si besoin, utilisez **⋯ → Relancer en administrateur**.
- **Tailles imposées** : certaines fenêtres refusent d'être plus petites qu'une taille minimale et peuvent déborder de leur case de mosaïque.
- **La souris** peut toujours passer sur l'écran masqué ; seules les fenêtres en sont protégées.
- Nid a été testé sur **une seule machine** : Windows 11, un écran 4K à 150 % et un écran 1080p à 100 %.
- L'exécutable n'est **pas signé** : Windows SmartScreen peut afficher un avertissement.

## Licence

MIT.
