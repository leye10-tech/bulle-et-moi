# Bulle & Moi

Compagnon interactif pour aider les enfants autistes à repérer et exprimer leurs sensations (chaud, froid) et leurs émotions, avec des jeux sur le réchauffement climatique.

Projet Innovation pour la santé connectée, groupe F : Angèle, Safae, Daphnée, Mariama.

## Ce que fait le boîtier

Une carte Arduino UNO mesure la température et l'humidité. Elle affiche des conseils sur un écran LCD 16×2, et l'enfant répond avec trois boutons de couleur :

| Bouton | Place | Rôle en mode jour |
|---|---|---|
| Bleu | gauche | « J'ai froid » |
| Jaune | milieu | « Je suis bien » |
| Rouge | droite | « J'ai chaud » |

| Mode | Activation | Résumé |
|---|---|---|
| Jour | par défaut | Mesure chaque seconde, conseils selon les boutons, alerte si T ≥ 30 °C ou T ≥ 28 °C avec H ≥ 70 % |
| Nuit | bleu + jaune 3 s | Sons coupés, enregistre les maximums, bilan et conseil au réveil |
| Jeu | jaune + rouge 2 s | Quiz banquise, aventure de Léo (6 mondes), « Fais pleuvoir » en soufflant sur le capteur |
| Émotions | bleu + rouge 2 s | Comment je me sens, pourquoi, ce dont j'ai besoin |

Dans tous les menus, le bouton rouge permet de sortir.

## Matériel

- Arduino UNO R3
- Capteur SHT31 (I2C, adresse 0x44)
- Écran LCD 16×2 HD44780, potentiomètre 10 kΩ pour le contraste
- 3 boutons poussoirs (bleu, jaune, rouge)
- Buzzer passif GT520
- Option : mini-ventilateur 5 V commandé par un transistor ou un module MOSFET

## Câblage

| Composant | Broches Arduino |
|---|---|
| SHT31 SDA / SCL | A4 / A5 |
| LCD RS, E, D4, D5, D6, D7 | 12, 11, 5, 4, 3, 2 |
| Bouton bleu / jaune / rouge (vers GND) | D13 / D8 / D7 |
| Buzzer | D10 |
| Ventilateur (option) | D6 (PWM) |

Les boutons n'ont pas besoin de résistance : le programme active les résistances de tirage internes (`INPUT_PULLUP`).

## Compiler et téléverser

**Avec PlatformIO** : ouvrir le dossier puis lancer `pio run -t upload`. Les bibliothèques sont listées dans `platformio.ini` :

```
adafruit/Adafruit SHT31 Library
adafruit/Adafruit BusIO
arduino-libraries/LiquidCrystal
```

**Avec Arduino IDE** : ouvrir `bulle_et_moi/bulle_et_moi.ino`, installer « Adafruit SHT31 Library », choisir la carte Arduino Uno, puis téléverser.

## Organisation du code

Tout le programme est dans `bulle_et_moi/bulle_et_moi.ino`. Il est non bloquant : `loop()` lit les boutons (avec anti-rebond), détecte les combinaisons, lit le capteur à intervalle régulier avec `millis()`, puis donne la main au mode actif.

- Seuils, durées et broches : constantes en haut du fichier.
- Questions du quiz et missions de Léo : tableaux en mémoire flash (`PROGMEM`), faciles à compléter. Chaque texte fait 16 caractères maximum et ne contient pas d'accents, que l'écran n'affiche pas.
- Jeux : machine à états (`enum EtapeJeu` + `switch`).
- Pour couper tous les sons : `sonsActifs = false`.
- Ventilateur branché : `ventilateurBranche = true`.

## Limites

Prototype pédagogique, non testé auprès du public cible. Ce n'est pas un dispositif médical.
