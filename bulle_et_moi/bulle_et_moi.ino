// =====================================================
//  BULLE & MOI  -  version 2 avec "Mode Jeu Planete"
//  Groupe F - Projet innovation sante
//
//  Nouveautes par rapport a la version 1 :
//   - MODE JEU (bouton JAUNE + ROUGE, maintenus 2 s)
//       Jeu 1 "Quiz Banquise" : bon geste ou pas pour
//              la planete ? Chaque bonne reponse
//              reconstruit la banquise de l'ours Bulle.
//       Jeu 2 "Fais pleuvoir" : souffler doucement sur
//              le capteur fait monter l'humidite, cree
//              de la pluie et fait pousser une foret.
//              (= aussi un exercice de respiration calme)
//   - 3 appuis rapides sur ROUGE -> "Va voir un adulte"
//   - Mini-ventilateur optionnel sur D6
//   - Textes stockes en memoire flash (F()) pour ne pas
//     saturer la RAM de l'Arduino UNO
//
//  Principes "adaptes TSA" respectes dans le jeu :
//   - jamais de punition : une erreur ne fait pas fondre
//     la banquise, on explique simplement
//   - pas de clignotement, ecrans stables et previsibles
//   - toujours le meme placement : GAUCHE / MILIEU / DROITE
//     et DROITE (rouge) = "Fin" pour sortir a tout moment
//   - sons doux, desactivables (sonsActifs)
// =====================================================


#include <Wire.h>
#include <Adafruit_SHT31.h>
#include <LiquidCrystal.h>
#include <avr/pgmspace.h>


// ===================================
// 1. CAPTEUR ET ECRAN
// ===================================


Adafruit_SHT31 capteur = Adafruit_SHT31();
LiquidCrystal lcd(12, 11, 5, 4, 3, 2);


// ===================================
// 2. BOUTONS, BUZZER, VENTILATEUR
// ===================================
// Disposition sur le boitier :
//   GAUCHE = BLEU (froid)   MILIEU = JAUNE (bien)   DROITE = ROUGE (chaud)


const int boutonChaud = 7;   // ROUGE  (droite)
const int boutonFroid = 13;   // BLEU   (gauche)
const int boutonBien  = 8;   // JAUNE  (milieu)


// BUZZER GT520 : signal sur D10
const int buzzer = 10;
// Passer a false pour desactiver tous les sons
const bool sonsActifs = true;


// Mini-ventilateur 5 V via transistor / module MOSFET sur D6
// Mettre true quand il est branche
const int  ventilateur = 6;
const bool ventilateurBranche = false;
const int  vitesseVentilateur = 150;      // 0..255 : souffle doux
const unsigned long dureeVentilateur = 30000;


// ===================================
// 3. SEUILS DE DEMONSTRATION
// ===================================


const float seuilChaleur = 30.0;
const float seuilChaleurHumide = 28.0;
const float seuilHumidite = 70.0;


// ===================================
// 4. DUREES EN MILLISECONDES
// ===================================


const unsigned long dureeConseil = 8000;
const unsigned long attenteCombinaison = 300; // temps pour appuyer sur 2 boutons
const unsigned long dureeAlerte = 5000;
const unsigned long intervalleAlerte = 30000;


const unsigned long dureeAppuiNuit = 3000;
const unsigned long intervalleNuit = 10000;


const unsigned long dureeBilan = 25000;
const unsigned long dureeConseilMatin = 5000;


const unsigned long dureeAppuiJeu = 2000;
const unsigned long fenetreAppuisChaud = 5000; // 3 appuis rouges en 5 s


// ===================================
// 5. VARIABLES DES MESURES
// ===================================


float temperature = 0;
float humidite = 0;
bool mesuresValides = false;


// ===================================
// 6. VARIABLES DU MODE NUIT
// ===================================


bool modeNuit = false;
float temperatureMaxNuit = -100;
float humiditeMaxNuit = -1;
bool mesuresNuitValides = false;


unsigned long debutAppuiNuit = 0;
bool combinaisonUtilisee = false;


// ===================================
// 7. GESTION DES MESSAGES
// ===================================


bool messageActif = false;
bool alerteActive = false;
bool bilanActif = false;
bool conseilMatinActif = false;
bool chaleurPrecedente = false;


unsigned long dernierReleve = 0;
unsigned long debutMessage = 0;
unsigned long derniereAlerte = 0;
unsigned long debutConseilMatin = 0;


int ancienChaud = HIGH;
int ancienFroid = HIGH;
int ancienBien = HIGH;


// Appuis en attente : on attend 300 ms pour savoir si c'est
// un appui simple ou le debut d'une combinaison
bool chaudEnAttente = false;
bool froidEnAttente = false;
bool bienEnAttente = false;
unsigned long debutAttenteChaud = 0;
unsigned long debutAttenteFroid = 0;
unsigned long debutAttenteBien = 0;


// 3 appuis rapides sur ROUGE
int compteurChaud = 0;
unsigned long debutSerieChaud = 0;


// Ventilateur
bool ventilateurAllume = false;
unsigned long debutVentilateur = 0;


// ===================================
// 8. VARIABLES DU MODE JEU
// ===================================


bool modeJeu = false;
unsigned long debutAppuiJeu = 0;
bool combinaisonJeuUtilisee = false;


// Etapes du jeu (machine a etats)
enum EtapeJeu {
  MENU,
  QUIZ_QUESTION,
  QUIZ_REPONSE,
  QUIZ_BANQUISE,
  QUIZ_FIN,
  PLUIE_INTRO,
  PLUIE_JEU,
  PLUIE_FIN,
  CHOIX_MONDE, AVENTURE_INTRO, AVENTURE_MARCHE, AVENTURE_ACTION, AVENTURE_RETOUR, AVENTURE_MEDAILLE, AVENTURE_FIN
};


EtapeJeu etape = MENU;
unsigned long debutEtape = 0;
unsigned long dernierAppuiJeu = 0;
const unsigned long inactiviteJeu = 60000;  // 1 min sans appui -> on sort


// Apres le jeu "pluie", le souffle a rechauffe/humidifie le
// capteur : on ignore les alertes chaleur pendant 1 minute
unsigned long finSouffle = 0;
bool soufflePasse = false;
const unsigned long recuperationCapteur = 60000;


// ---- Quiz banquise ----
struct Question {
  char geste[17];   // ligne 1 (16 caracteres max)
  bool bonGeste;    // true = bon pour la planete
  char info[17];    // explication (16 caracteres max)
};


// Textes sans accents : l'ecran LCD ne les affiche pas
const Question questions[] PROGMEM = {
  { "Eteindre lumiere", true,  "Moins d'energie" },
  { "Prendre le velo",  true,  "Pas de fumee !" },
  { "Eau qui coule",    false, "Ferme robinet" },
  { "Jeter par terre",  false, "A la poubelle !" },
  { "Trier dechets",    true,  "On recycle !" },
  { "Planter un arbre", true,  "Il mange le CO2" },
  { "Voiture a 2 pas",  false, "Marcher = mieux" },
  { "Douche rapide",    true,  "Moins d'eau" },
  { "Clim a fond",      false, "Ferme les volets" },
  { "Manger local",     true,  "Moins de camions" },
  { "TV allumee seule", false, "Eteins-la !" },
  { "Prendre gourde",   true,  "Moins plastique" },
  { "Prendre le bus",   true,  "Moins de fumee" },
  { "Sac plastique",    false, "Prends un panier" },
  { "Chargeur branche", false, "Debranche-le !" }
};


const int nbQuestions = sizeof(questions) / sizeof(questions[0]);
const int questionsParPartie = 5;


int ordre[nbQuestions];
int numeroQuestion = 0;
int banquise = 6;            // nombre de blocs de glace (0..16)
const int banquiseDepart = 6;
int bonnesReponses = 0;
bool derniereReponseJuste = false;
Question questionActuelle;


// ---- Jeu pluie ----
float humiditeDepart = 0;
int arbres = 0;
const int arbresObjectif = 8;
const float seuilSouffle = 3.0;     // +3 % d'humidite = il pleut
unsigned long dernierePluie = 0;


// ===================================
// 9. DESSINS PERSONNALISES (5x8)
// ===================================


const byte ICONE_OURS   = 0;
const byte ICONE_EAU    = 1;
const byte ICONE_COEUR  = 2;
const byte ICONE_NUAGE  = 3;
const byte ICONE_GOUTTE = 4;
const byte ICONE_ARBRE  = 5;
const byte ICONE_SOURIRE = 6;
const byte ICONE_POUSSE = 7;
const byte BLOC_GLACE   = 0xFF;  // bloc plein, deja dans l'ecran


byte dessinOurs[8]   = {0b10001, 0b11111, 0b10101, 0b11111, 0b01110, 0b11111, 0b11111, 0b01010};
byte dessinEau[8]    = {0b00000, 0b00000, 0b00000, 0b01000, 0b10101, 0b00010, 0b11111, 0b11111};
byte dessinCoeur[8]  = {0b00000, 0b01010, 0b11111, 0b11111, 0b01110, 0b00100, 0b00000, 0b00000};
byte dessinNuage[8]  = {0b00000, 0b01100, 0b11110, 0b11111, 0b11111, 0b00000, 0b00000, 0b00000};
byte dessinGoutte[8] = {0b00100, 0b00100, 0b01110, 0b01110, 0b11111, 0b11111, 0b01110, 0b00000};
byte dessinArbre[8]  = {0b00100, 0b01110, 0b11111, 0b01110, 0b11111, 0b00100, 0b00100, 0b00100};
byte dessinSourire[8]= {0b00000, 0b01010, 0b01010, 0b00000, 0b10001, 0b01110, 0b00000, 0b00000};
byte dessinPousse[8] = {0b00000, 0b00000, 0b00000, 0b01010, 0b00100, 0b00100, 0b00100, 0b00000};


// ===================================
// 10. SONS DISCRETS DU BUZZER
// ===================================


void jouerNote(int frequence, int duree) {
  if (!sonsActifs || modeNuit) return;
  tone(buzzer, frequence);
  delay(duree);
  noTone(buzzer);
}


void sonChaud() { jouerNote(262, 120); }


void sonFroid() {
  jouerNote(392, 120); delay(80);
  jouerNote(330, 120); delay(80);
  jouerNote(262, 200);
}


void sonBien() {
  jouerNote(262, 120); delay(100);
  jouerNote(330, 160);
}


void sonReveil() {
  jouerNote(262, 120); delay(100);
  jouerNote(330, 120); delay(100);
  jouerNote(392, 200);
}


// Sons du jeu : courts et doux
void sonBravo() {
  jouerNote(330, 100); delay(60);
  jouerNote(392, 100); delay(60);
  jouerNote(523, 160);
}


void sonEssaie() {        // neutre, pas un son "d'echec"
  jouerNote(330, 150);
}


void sonGoutte() {
  jouerNote(659, 40);
}


// ===================================
// 11. AFFICHAGE
// ===================================


// Les textes entre F("...") restent en memoire flash
void afficherMessage(const __FlashStringHelper* ligne1,
                     const __FlashStringHelper* ligne2) {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(ligne1);
  lcd.setCursor(0, 1);
  lcd.print(ligne2);
}


void afficherBilan() {
  lcd.clear();


  if (!mesuresNuitValides) {
    lcd.print(F("Aucune mesure"));
    return;
  }


  lcd.setCursor(0, 0);
  lcd.print(F("Temp max: "));
  lcd.print(temperatureMaxNuit, 1);
  lcd.print(F("C"));


  lcd.setCursor(0, 1);
  lcd.print(F("Hum max : "));
  lcd.print(humiditeMaxNuit, 1);
  lcd.print(F("%"));
}


void afficherConseilMatin() {
  if (!mesuresNuitValides) {
    afficherMessage(F("Pas de bilan"), F("disponible"));
  }
  else if (temperatureMaxNuit >= 28.0 && humiditeMaxNuit >= 70.0) {
    afficherMessage(F("Nuit chaude et"), F("humide !"));
  }
  else if (temperatureMaxNuit >= 28.0) {
    afficherMessage(F("Nuit tres chaude"), F("Attention !"));
  }
  else if (temperatureMaxNuit >= 26.0) {
    afficherMessage(F("Nuit chaude !"), F("Bois de l'eau"));
  }
  else {
    afficherMessage(F("Nuit agreable !"), F("Bonne journee !"));
  }
}


void afficherMesures() {
  lcd.setCursor(0, 0);
  lcd.print(F("Temp: "));
  lcd.print(temperature, 1);
  lcd.print(F(" C   "));


  lcd.setCursor(0, 1);
  lcd.print(F("Hum : "));
  lcd.print(humidite, 1);
  lcd.print(F(" %   "));
}


// ===================================
// 12. VENTILATEUR
// ===================================


void allumerVentilateur() {
  if (!ventilateurBranche || modeNuit) return;
  analogWrite(ventilateur, vitesseVentilateur);
  ventilateurAllume = true;
  debutVentilateur = millis();
}


void eteindreVentilateur() {
  if (ventilateurBranche) analogWrite(ventilateur, 0);
  ventilateurAllume = false;
}


// ===================================
// 13. FONCTIONS DU MODE JEU
// ===================================


void changerEtape(EtapeJeu nouvelle) {
  etape = nouvelle;
  debutEtape = millis();
}


void afficherMenuJeu() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.write(ICONE_OURS);
  lcd.print(F(" Choisis un jeu"));
  lcd.setCursor(0, 1);
  //            GAUCHE  MILIEU  DROITE
  lcd.print(F("Quiz  Leo    Fin"));
}


bool attendreRelacheJeu = false;
void entrerModeJeu() {
  attendreRelacheJeu = true;
  modeJeu = true;
  messageActif = false;
  alerteActive = false;
  chaudEnAttente = froidEnAttente = bienEnAttente = false;
  dernierAppuiJeu = millis();
  sonBien();
  changerEtape(MENU);
  afficherMenuJeu();
}


void restaurerDessins();
void quitterModeJeu() {
  restaurerDessins();
  modeJeu = false;
  if (etape == PLUIE_INTRO || etape == PLUIE_JEU || etape == PLUIE_FIN) {
    soufflePasse = true;
    finSouffle = millis();
  }
  afficherMessage(F("A bientot !"), F("Fin du jeu"));
  messageActif = true;
  debutMessage = millis();
}


// ---------- Quiz banquise ----------


void melangerQuestions() {
  for (int i = 0; i < nbQuestions; i++) ordre[i] = i;
  for (int i = nbQuestions - 1; i > 0; i--) {
    int j = random(i + 1);
    int tmp = ordre[i];
    ordre[i] = ordre[j];
    ordre[j] = tmp;
  }
}


// Banquise : ligne 2 = blocs de glace puis de l'eau,
//            ligne 1 = l'ours Bulle sur le bord de la glace
void afficherBanquise() {
  lcd.clear();
  int positionOurs = banquise > 0 ? banquise - 1 : 0;


  // Le score "x/16" se place du cote ou il ne gene pas l'ours
  lcd.setCursor(positionOurs <= 9 ? 11 : 0, 0);
  lcd.print(banquise);
  lcd.print(F("/16"));


  lcd.setCursor(positionOurs, 0);
  lcd.write(ICONE_OURS);


  lcd.setCursor(0, 1);
  for (int i = 0; i < 16; i++) {
    lcd.write(i < banquise ? BLOC_GLACE : ICONE_EAU);
  }
}


void afficherQuestion() {
  memcpy_P(&questionActuelle, &questions[ordre[numeroQuestion]],
           sizeof(Question));


  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(questionActuelle.geste);
  lcd.setCursor(0, 1);
  //            GAUCHE  MILIEU  DROITE
  lcd.print(F("NON    OUI   Fin"));
}


void demarrerQuiz() {
  melangerQuestions();
  numeroQuestion = 0;
  banquise = banquiseDepart;
  bonnesReponses = 0;


  afficherMessage(F("Aide Bulle !"), F("Bon geste = OUI"));
  delay(2500);
  afficherBanquise();
  delay(2500);


  changerEtape(QUIZ_QUESTION);
  afficherQuestion();
}


void repondreQuiz(bool reponseOui) {
  derniereReponseJuste = (reponseOui == questionActuelle.bonGeste);


  lcd.clear();
  lcd.setCursor(0, 0);


  if (derniereReponseJuste) {
    bonnesReponses++;
    banquise += 2;
    if (banquise > 16) banquise = 16;
    lcd.print(F("Bravo ! "));
    lcd.write(ICONE_SOURIRE);
    sonBravo();
  }
  else {
    // Pas de punition : on explique, la glace ne fond pas
    if (questionActuelle.bonGeste) lcd.print(F("C'est bon geste"));
    else                           lcd.print(F("Geste a eviter"));
    sonEssaie();
  }


  lcd.setCursor(0, 1);
  lcd.print(questionActuelle.info);


  changerEtape(QUIZ_REPONSE);
}


void afficherFinQuiz() {
  lcd.clear();
  lcd.setCursor(0, 0);
  if (bonnesReponses >= 4) {
    lcd.print(F("Banquise sauvee"));
  } else {
    lcd.print(F("Merci pour Bulle"));
  }
  lcd.setCursor(0, 1);
  for (int i = 0; i < bonnesReponses; i++) lcd.write(ICONE_COEUR);
  lcd.print(F(" "));
  lcd.print(bonnesReponses);
  lcd.print(F("/"));
  lcd.print(questionsParPartie);
  lcd.print(F(" "));
  lcd.write(ICONE_OURS);
  sonBravo();
}


// ---------- Aventure climatique de Leo ----------
// Tous les textes de mission sont limites a 16 caracteres.
struct MissionLeo {
  char situation[17]; char choix[17]; char bravo[17]; char aide[17];
  byte bon; byte dessin; byte repetitions;
};
const MissionLeo missionsLeo[] PROGMEM = {
  {"Plante un arbre", "Graine Eau   Fin", "Un arbre pousse", "Plante la graine", 0, 0, 3},
  {"Arbre a soif",   "Rien  Eau   Fin", "Arbre arrose",    "Arrose la terre", 1, 0, 2},
  {"Leo a trop chaud","Eau   Pull  Fin", "Leo boit !",      "Donne de l'eau", 0, 1, 1},
  {"Soleil en ville", "Soleil Ombre Fin", "Leo est au frais", "Va sous un arbre", 1, 1, 1},
  {"Dechet sur rive", "Prends Rien  Fin", "Rive plus propre", "Ramasse dechet", 0, 2, 3},
  {"Robinet ouvert", "Rien Ferme   Fin", "Eau economisee", "Ferme le robinet", 1, 2, 1},
  {"Petit trajet",   "Velo  Auto  Fin", "Moins de CO2",    "Essaie le velo", 0, 3, 1},
  {"Trajet plus long","Auto  Bus   Fin", "Trajet partage",  "Essaie le bus", 1, 3, 1},
  {"Lampe inutile",  "Off   On    Fin", "Energie sauvee",  "Eteins la lampe", 0, 4, 2},
  {"Chaud dehors",   "Ouvre Ferme Fin", "Moins de chaleur", "Ferme les volets", 1, 4, 1},
  {"Bulle a chaud",  "Ombre Pull  Fin", "Bulle au frais",  "Choisis le frais", 0, 5, 1},
  {"Pour le climat", "Seul  Tous   Fin", "Agir ensemble !", "Agir ensemble", 1, 5, 1}
};
const char mondesLeo[6][17] PROGMEM = {"1 Foret", "2 Ville chaude", "3 Riviere", "4 Transports", "5 Maison", "6 Banquise"};
const byte NB_MISSIONS_LEO = sizeof(missionsLeo)/sizeof(missionsLeo[0]);
// 2 caracteres pour Leo (normal / heureux), 1 pour le decor.
const byte spritesLeo[8][8] PROGMEM = {
 {4,10,4,14,4,4,10,17}, {4,14,4,21,14,4,10,17},
 {4,14,31,14,4,4,4,0}, {31,21,31,21,31,21,31,31},
 {0,0,10,21,0,10,21,0}, {0,4,10,31,17,10,0,0},
 {4,14,31,17,21,21,31,0}, {0,0,31,31,31,0,0,0}
};
byte missionLeo = 0, positionLeo = 0, actionsLeo = 0, medaillesLeo = 0;
byte choixMondeLeo = 0, mondesTerminesLeo = 0;
bool actionJusteLeo = false, finaleLeoVue = false;
MissionLeo missionCouranteLeo;
void chargerSpriteLeo(byte slot, byte sprite) {
  byte pixels[8]; memcpy_P(pixels, spritesLeo[sprite], 8); lcd.createChar(slot,pixels);
}
void restaurerDessins() {
  lcd.createChar(ICONE_OURS,dessinOurs); lcd.createChar(ICONE_EAU,dessinEau);
  lcd.createChar(ICONE_COEUR,dessinCoeur); lcd.createChar(ICONE_NUAGE,dessinNuage);
  lcd.createChar(ICONE_GOUTTE,dessinGoutte); lcd.createChar(ICONE_ARBRE,dessinArbre);
  lcd.createChar(ICONE_SOURIRE,dessinSourire); lcd.createChar(ICONE_POUSSE,dessinPousse);
}
void afficherForet() {
  lcd.setCursor(0,1);
  for (int i=0;i<arbresObjectif;i++) lcd.write(i<arbres?ICONE_ARBRE:ICONE_POUSSE);
  lcd.print(F(" EAU Fin"));
}
void demarrerPluie() {
  restaurerDessins(); arbres=0; humiditeDepart=humidite; dernierePluie=millis();
  missionLeo=0;
  afficherMessage(F("La terre a soif"),F("Souffle ou jaune"));
  changerEtape(PLUIE_INTRO);
}
void majPluie(unsigned long maintenant, bool appuiEau) {
  float difference = mesuresValides ? humidite-humiditeDepart : 0;
  static unsigned long dernierAffichage=0;
  if (appuiEau || (difference>=seuilSouffle && maintenant-dernierePluie>=1000)) {
    dernierePluie=maintenant;
    if (arbres<arbresObjectif) { arbres++; sonGoutte(); }
  }
  if (difference>=1.0) { soufflePasse=true; finSouffle=maintenant; }
  if (appuiEau || maintenant-dernierAffichage>=250) {
    dernierAffichage=maintenant;
    lcd.setCursor(0,0); lcd.print(F("                ")); lcd.setCursor(0,0);
    if (difference>=seuilSouffle || appuiEau) {
      lcd.write(ICONE_NUAGE); lcd.write(ICONE_NUAGE); lcd.write(' ');
      lcd.write(ICONE_GOUTTE); lcd.write(ICONE_GOUTTE); lcd.write(ICONE_GOUTTE); lcd.print(F(" Pluie !"));
    } else if (difference>=1.0) { lcd.write(ICONE_NUAGE); lcd.print(F(" Nuages !")); }
    else lcd.print(F("Souffle ou jaune"));
    afficherForet();
  }
  if (arbres>=arbresObjectif) {
    afficherMessage(F("Foret retrouvee"),F("Bravo !")); sonBravo(); changerEtape(PLUIE_FIN);
  }
}
void afficherMarcheLeo() {
  lcd.clear(); lcd.setCursor(0,0); lcd.print(F("<     >      Fin"));
  lcd.setCursor(0,1);
  for(byte i=0;i<16;i++) {
    if(i==positionLeo) lcd.write((byte)0);
    else if(i==13 || i==5) lcd.write((byte)2);
    else lcd.write(' ');
  }
}
void afficherActionLeo() {
  lcd.clear();
  if(strlen(missionCouranteLeo.situation)<=15) lcd.write((byte)0);
  lcd.print(missionCouranteLeo.situation);
  lcd.setCursor(0,1); lcd.print(missionCouranteLeo.choix);
}
void commencerMissionLeo() {
  memcpy_P(&missionCouranteLeo,&missionsLeo[missionLeo],sizeof(MissionLeo));
  actionsLeo=0; positionLeo=10;
  chargerSpriteLeo(0,0); chargerSpriteLeo(1,1); chargerSpriteLeo(2,2+missionCouranteLeo.dessin);
  if(missionLeo%2==0) {
    char titre[17]; memcpy_P(titre,mondesLeo[missionLeo/2],17);
    lcd.clear(); lcd.print(titre); lcd.setCursor(0,1); lcd.print(F("A toi de jouer"));
    changerEtape(AVENTURE_INTRO);
  } else { changerEtape(AVENTURE_MARCHE); afficherMarcheLeo(); }
}
void repondreLeo(byte choix) {
  actionJusteLeo = choix==missionCouranteLeo.bon;
  lcd.clear();
  if(actionJusteLeo) {
    actionsLeo++; lcd.write((byte)1); lcd.setCursor(2,0); lcd.print(F("Bravo !"));
    lcd.setCursor(0,1); lcd.print(missionCouranteLeo.bravo); sonBravo();
    if(missionCouranteLeo.repetitions>1) { lcd.setCursor(10,0); lcd.print(actionsLeo); lcd.print(F("/")); lcd.print(missionCouranteLeo.repetitions); }
  } else {
    lcd.print(F("Essaie encore")); lcd.setCursor(0,1); lcd.print(missionCouranteLeo.aide); sonEssaie();
  }
  changerEtape(AVENTURE_RETOUR);
}
// Menu libre : 0 = pluie, 1..6 = mondes.
void afficherChoixMondeLeo() {
  restaurerDessins();
  lcd.clear();
  if (choixMondeLeo == 0) lcd.print(F("0 Fais pleuvoir"));
  else {
    char titre[17]; memcpy_P(titre, mondesLeo[choixMondeLeo-1], 17);
    lcd.print(titre);
    if (mondesTerminesLeo & (1 << (choixMondeLeo-1))) {
      lcd.setCursor(15,0); lcd.write(ICONE_COEUR);
    }
  }
  lcd.setCursor(0,1); lcd.print(F("Suiv. OK     Fin"));
  changerEtape(CHOIX_MONDE);
}
void avancerMissionLeo() {
  missionLeo++;
  if(missionLeo%2==0) {
    byte mondeFini = missionLeo/2-1;
    byte masque = 1 << mondeFini;
    if (!(mondesTerminesLeo & masque)) { mondesTerminesLeo |= masque; medaillesLeo++; }
    lcd.clear(); lcd.print(F("Monde termine !")); lcd.setCursor(0,1);
    for(byte i=0;i<medaillesLeo;i++) lcd.write((byte)0xFF);
    lcd.print(F(" /6")); changerEtape(AVENTURE_MEDAILLE);
  } else commencerMissionLeo();
}

// ---------- Boucle du jeu ----------


void gererJeu(unsigned long maintenant,
              bool appuiGauche, bool appuiMilieu, bool appuiDroite) {


  if (appuiGauche || appuiMilieu || appuiDroite) {
    dernierAppuiJeu = maintenant;
  }


  // ROUGE (droite) = Fin, a tout moment
  if (appuiDroite) {
    quitterModeJeu();
    return;
  }


  // Trop longtemps sans toucher : retour au mode normal
  if (etape < PLUIE_INTRO &&
      maintenant - dernierAppuiJeu >= inactiviteJeu) {
    quitterModeJeu();
    return;
  }


  switch (etape) {


    case MENU:
      if (appuiGauche) demarrerQuiz();
      else if (appuiMilieu) { choixMondeLeo=0; afficherChoixMondeLeo(); }
      break;


    case QUIZ_QUESTION:
      if (appuiGauche) repondreQuiz(false);       // NON
      else if (appuiMilieu) repondreQuiz(true);   // OUI
      break;


    case QUIZ_REPONSE:
      if (maintenant - debutEtape >= 3500) {
        afficherBanquise();
        changerEtape(QUIZ_BANQUISE);
      }
      break;


    case QUIZ_BANQUISE:
      if (maintenant - debutEtape >= 2500) {
        numeroQuestion++;
        if (numeroQuestion >= questionsParPartie) {
          afficherFinQuiz();
          changerEtape(QUIZ_FIN);
        } else {
          changerEtape(QUIZ_QUESTION);
          afficherQuestion();
        }
      }
      break;


    case QUIZ_FIN:
      if (maintenant - debutEtape >= 6000) {
        changerEtape(MENU);
        afficherMenuJeu();
      }
      break;


    case CHOIX_MONDE:
      if (appuiGauche) { choixMondeLeo=(choixMondeLeo+1)%7; afficherChoixMondeLeo(); }
      else if (appuiMilieu) {
        if (choixMondeLeo==0) demarrerPluie();
        else { missionLeo=2*(choixMondeLeo-1); commencerMissionLeo(); }
      }
      break;
    case PLUIE_INTRO:
      if (maintenant-debutEtape>=2500 || appuiMilieu) {
        humiditeDepart=humidite; lcd.clear(); changerEtape(PLUIE_JEU);
      }
      break;
    case PLUIE_JEU:
      majPluie(maintenant,appuiMilieu);
      break;
    case PLUIE_FIN:
      if(maintenant-debutEtape>=2500) {
        chargerSpriteLeo(0,1); lcd.clear(); lcd.write((byte)0); lcd.print(F(" Salut !"));
        lcd.setCursor(0,1); lcd.print(F("Moi c'est Leo"));
        changerEtape(AVENTURE_INTRO);
        positionLeo=255; // ecran de rencontre avant le premier monde
      }
      break;
    case AVENTURE_INTRO:
      if(maintenant-debutEtape>=2500 || appuiMilieu) {
        if(positionLeo==255) { choixMondeLeo=1; afficherChoixMondeLeo(); }
        else { changerEtape(AVENTURE_MARCHE); afficherMarcheLeo(); }
      }
      break;
    case AVENTURE_MARCHE:
      if(appuiGauche && positionLeo>0) { positionLeo--; afficherMarcheLeo(); }
      if(appuiMilieu && positionLeo<13) { positionLeo++; afficherMarcheLeo(); }
      if(positionLeo==13 || positionLeo==5) { changerEtape(AVENTURE_ACTION); afficherActionLeo(); }
      break;
    case AVENTURE_ACTION:
      if(appuiGauche) repondreLeo(0);
      else if(appuiMilieu) repondreLeo(1);
      break;
    case AVENTURE_RETOUR:
      if(maintenant-debutEtape>=2300) {
        if(actionJusteLeo && actionsLeo>=missionCouranteLeo.repetitions) avancerMissionLeo();
        else { changerEtape(AVENTURE_ACTION); afficherActionLeo(); }
      }
      break;
    case AVENTURE_MEDAILLE:
      if(maintenant-debutEtape>=2500 || appuiMilieu) {
        if(medaillesLeo==6 && !finaleLeoVue) {
          finaleLeoVue=true;
          restaurerDessins(); lcd.clear(); lcd.print(F("Bravo gardien !")); lcd.setCursor(0,1);
          lcd.write(ICONE_OURS); lcd.write(ICONE_COEUR); lcd.write(ICONE_ARBRE);
          lcd.print(F(" 6/6 mondes")); changerEtape(AVENTURE_FIN); sonBravo();
        } else { choixMondeLeo=(choixMondeLeo%6)+1; afficherChoixMondeLeo(); }
      }
      break;
    case AVENTURE_FIN:
      if(appuiMilieu || appuiGauche) afficherChoixMondeLeo();
      break;
  }
}


// ===================================
// 14. INITIALISATION
// ===================================



// MODE EMOTIONS - bleu + rouge, 2 secondes
bool modeEmotions = false, attendreRelacheEmo = false;
unsigned long debutComboEmo = 0, debutRougeEmo = 0, dernierBoutonEmo = 0;
bool rougeEmo = false, alerteEmo = false;
byte niveauEmo = 0, choixEmo = 0, causeEmo = 0, actionEmo = 0, bilanEmo = 0;
const char nomsEmo[][15] PROGMEM = {"Content","Triste","En colere","J'ai peur","Stresse","Fatigue","Sature","Je ne sais pas"};
const byte debutsEmo[] PROGMEM = {0,6,12,18,24,30,36,44,51};
const char causesEmo[][19] PROGMEM = {"J'aime activite","J'ai reussi","Avec un proche","Bien au calme","Fier de moi","Je ne sais pas","Un proche manque","On m'a blesse","J'ai rate","Je suis seul","Activite finie","Je ne sais pas","Trop de bruit","Un changement","On me comprend pas","C'est difficile","On me derange","Je ne sais pas","Bruit inhabituel","Lieu nouveau","Suite inconnue","Dans le noir","On me fait peur","Je ne sais pas","Trop de travail","Trop de monde","Planning change","Tache difficile","Je dois attendre","Je ne sais pas","Mal dormi","Trop travaille","J'ai trop chaud","Trop bouge","Trop de stimuli","Je ne sais pas","Trop de bruit","Trop de lumiere","Trop de monde","Habit genant","Odeur genante","Trop de choses","Texture genante","Je ne sais pas","Envie de pleurer","Besoin de bouger","Besoin de silence","J'ai mal","Activite genante","Sensation bizarre","Je ne sais pas"};
const byte liensEmo[][3] PROGMEM = {{0,1,2},{3,4,5},{6,7,8},{9,10,11},{1,12,13},{14,15,4},{16,17,18},{19,20,21},{22,19,23},{24,25,26},{27,10,28},{29,21,19},{30,29,31},{32,33,22},{34,19,35},{19,22,23},{36,20,37},{11,22,19},{20,30,32},{38,39,2},{32,33,2},{40,41,42},{20,43,19},{38,29,2},{44,19,22},{29,36,24},{33,32,2},{19,45,22},{26,11,46},{47,19,22},{10,37,47},{22,48,10},{49,50,37},{51,49,10},{29,31,22},{10,19,47},{30,29,31},{52,53,19},{20,36,37},{54,55,19},{20,56,53},{57,22,58},{59,60,19},{29,36,37},{25,29,21},{61,62,22},{30,31,53},{37,63,19},{22,27,4},{21,19,2},{15,19,29}};
const char actionsEmo[][18] PROGMEM = {"Continuer","Partager ma joie","Prendre du temps","Montrer succes","En parler","Recommencer","Rester ensemble","Jouer ensemble","Discuter","Profiter du calme","Me reposer","Toucher texture","Garder souvenir","Sourire","Profiter du calme","Ne rien faire","Parler a adulte","Voir une photo","Demander appel","Demander aide","M'eloigner","Montrer ressenti","Faire une pause","Reessayer apres","Voir un proche","Avoir compagnie","Choisir activite","Autre activite","Quand rejouer ?","Aller au calme","Mettre casque","Moins de bruit","Une explication","Voir mon planning","Montrer ecran","Dire autrement","Avoir espace","Prevenir adulte","Avec un adulte","Observer","Plus de lumiere","Appeler adulte","Lieu eclaire","Adulte de conf.","Une chose a fois","Petites etapes","Demander duree","Activite calme","Moins de taches","Boire de l'eau","Aller au frais","M'asseoir","Moins de lumiere","Changer de lieu","Ajuster habit","Me changer","Demander aerer","Arreter activite","Moins de stimuli","Ne plus toucher","Autre texture","Bouger au calme","Marcher","Montrer douleur"};
const char bilansEmo[][15] PROGMEM = {"Ca va mieux","Pareil","Moins bien","Je ne sais pas"};
byte indexCauseEmo() { return pgm_read_byte(&debutsEmo[choixEmo]) + causeEmo; }
byte nombreCausesEmo() { return pgm_read_byte(&debutsEmo[choixEmo+1])-pgm_read_byte(&debutsEmo[choixEmo]); }

// Interface emotion : question stable, puis choix numerote. Aucun defilement automatique.
bool questionEmo = true;
const byte visagesEmo[8][8] PROGMEM = {
 {0,14,17,21,17,21,10,4}, {0,14,17,21,17,10,21,14},
 {0,14,27,21,17,14,17,14}, {0,14,17,21,17,4,10,14},
 {0,14,17,21,17,10,21,14}, {0,14,17,27,17,14,17,14},
 {0,14,17,27,17,21,17,14}, {0,14,17,1,6,4,0,4}
};
void ligneEmo(const char* s, byte row) {
  lcd.setCursor(0,row); byte i=0;
  for (; i<16 && s[i]; ++i) lcd.write(s[i]);
  for (; i<16; ++i) lcd.write(' ');
}
void choixTexteEmo(const char* adresse, byte index, byte total, bool visage) {
  char buf[33]; strcpy_P(buf, adresse);
  char ligne[17]; byte len=strlen(buf);
  lcd.clear();
  if (len <= (visage ? 14 : 16)) {
    if(visage) { byte dessin[8]; memcpy_P(dessin,visagesEmo[choixEmo],8); lcd.createChar(7,dessin); lcd.setCursor(0,0); lcd.write((byte)7); lcd.write(' '); }
    else lcd.setCursor(0,0);
    lcd.print(buf);
    snprintf(ligne,sizeof(ligne),"%u/%u > OK Ret",index+1,total); ligneEmo(ligne,1);
  } else {
    byte coupe=16; while(coupe && buf[coupe]!=' ') --coupe; if(!coupe) coupe=16;
    memcpy(ligne,buf,coupe); ligne[coupe]=0; ligneEmo(ligne,0);
    byte suite=coupe+(buf[coupe]==' '); ligneEmo(buf+suite,1);
  }
}
void afficherEmo() {
  if(questionEmo && niveauEmo<=2) {
    if(niveauEmo==0) afficherMessage(F("Comment te sens"),F("tu ?  Jaune=OK"));
    else if(niveauEmo==1) afficherMessage(F("Sais-tu pourquoi"),F("?     Jaune=OK"));
    else afficherMessage(F("Que veux-tu"),F("faire? Jaune=OK"));
    return;
  }
  if(niveauEmo==0) {
    if(choixEmo==8) afficherMessage(F("Besoin d'aide"),F("9/9 > OK Ret"));
    else choixTexteEmo(nomsEmo[choixEmo],choixEmo,9,true);
  } else if(niveauEmo==1) choixTexteEmo(causesEmo[indexCauseEmo()],causeEmo,nombreCausesEmo(),false);
  else if(niveauEmo==2) {
    if(actionEmo==3) afficherMessage(F("Passer ce choix"),F("4/5 > OK Ret"));
    else if(actionEmo==4) afficherMessage(F("Demander aide"),F("5/5 > OK Ret"));
    else choixTexteEmo(actionsEmo[pgm_read_byte(&liensEmo[indexCauseEmo()][actionEmo])],actionEmo,5,false);
  } else if(niveauEmo==3) {
    // Message choisi, stable, a montrer a un adulte. Deux pages manuelles si necessaire.
    const char* p=actionsEmo[pgm_read_byte(&liensEmo[indexCauseEmo()][actionEmo])];
    char buf[33]; strcpy_P(buf,p); lcd.clear();
    if(strlen(buf)<=16) { lcd.print(F("Je voudrais :")); ligneEmo(buf,1); }
    else { byte c=16; while(c && buf[c]!=' ') --c; if(!c)c=16; char l[17]; memcpy(l,buf,c); l[c]=0; ligneEmo(l,0); ligneEmo(buf+c+(buf[c]==' '),1); }
  } else if(niveauEmo==4) {
    if(questionEmo) afficherMessage(F("Et maintenant ?"),F("Jaune=OK"));
    else choixTexteEmo(bilansEmo[bilanEmo],bilanEmo,4,false);
  } else if(niveauEmo==6) afficherMessage(F("J'ai besoin"),F("d'aide, stp"));
  else if(bilanEmo==2) afficherMessage(F("Parle a un"),F("adulte, stp"));
  else afficherMessage(F("Prends ton temps"),F("Jaune: recomm."));
}
void quitterEmo() {
  modeEmotions=false; rougeEmo=false; restaurerDessins(); lcd.clear();
  chaudEnAttente=froidEnAttente=bienEnAttente=false;
  derniereAlerte=millis()-intervalleAlerte;
}
void entrerEmo() {
  modeEmotions=true; attendreRelacheEmo=true; niveauEmo=0; choixEmo=0; causeEmo=0; actionEmo=0; bilanEmo=0;
  questionEmo=true; rougeEmo=false; alerteEmo=false; messageActif=false; alerteActive=false;
  chaudEnAttente=froidEnAttente=bienEnAttente=false; noTone(buzzer); afficherEmo();
}
void gererEmo(unsigned long now, bool bleu, bool jaune, int rouge, byte nb) {
  if(attendreRelacheEmo) { if(!nb) attendreRelacheEmo=false; return; }
  if(rouge==LOW && nb==1) {
    if(!rougeEmo) { rougeEmo=true; debutRougeEmo=now; }
    if(now-debutRougeEmo>=1500) quitterEmo();
    return;
  }
  if(rougeEmo) {
    rougeEmo=false;
    if(nb) return;
    if(niveauEmo==6) { niveauEmo=0; choixEmo=0; }
    else if(niveauEmo==0) { quitterEmo(); return; }
    else if(niveauEmo==4 && actionEmo==3) niveauEmo=2;
    else --niveauEmo;
    questionEmo=false; dernierBoutonEmo=now; afficherEmo(); return;
  }
  if(nb!=1 || now-dernierBoutonEmo<180 || (!bleu && !jaune)) return;
  dernierBoutonEmo=now;
  if(questionEmo) { questionEmo=false; afficherEmo(); return; }
  if(bleu) {
    if(niveauEmo==0) choixEmo=(choixEmo+1)%9;
    else if(niveauEmo==1) causeEmo=(causeEmo+1)%nombreCausesEmo();
    else if(niveauEmo==2) actionEmo=(actionEmo+1)%5;
    else if(niveauEmo==4) bilanEmo=(bilanEmo+1)%4;
    else return;
  } else if(jaune) {
    if(niveauEmo==0) { if(choixEmo==8) niveauEmo=6; else {niveauEmo=1; causeEmo=0; questionEmo=true;} }
    else if(niveauEmo==1) {niveauEmo=2; actionEmo=0; questionEmo=true;}
    else if(niveauEmo==2) { if(actionEmo==4) niveauEmo=6; else if(actionEmo==3) {niveauEmo=4; bilanEmo=0; questionEmo=true;} else niveauEmo=3; }
    else if(niveauEmo==3) {niveauEmo=4; bilanEmo=0; questionEmo=true;}
    else if(niveauEmo==4) niveauEmo=5;
    else {niveauEmo=0; choixEmo=0; questionEmo=true;}
  }
  afficherEmo();
}

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);


  lcd.createChar(ICONE_OURS,   dessinOurs);
  lcd.createChar(ICONE_EAU,    dessinEau);
  lcd.createChar(ICONE_COEUR,  dessinCoeur);
  lcd.createChar(ICONE_NUAGE,  dessinNuage);
  lcd.createChar(ICONE_GOUTTE, dessinGoutte);
  lcd.createChar(ICONE_ARBRE,  dessinArbre);
  lcd.createChar(ICONE_SOURIRE, dessinSourire);
  lcd.createChar(ICONE_POUSSE, dessinPousse);


  pinMode(boutonChaud, INPUT_PULLUP);
  pinMode(boutonFroid, INPUT_PULLUP);
  pinMode(boutonBien, INPUT_PULLUP);
  pinMode(buzzer, OUTPUT);
  noTone(buzzer);
  pinMode(ventilateur, OUTPUT);
  eteindreVentilateur();


  randomSeed(analogRead(A0));   // A0 non branchee = hasard


  afficherMessage(F("Bulle & Moi"), F("Demarrage..."));


  if (!capteur.begin(0x44)) {
    afficherMessage(F("Erreur capteur"), F(""));
    while (1);
  }


  delay(2000);
  lcd.clear();
  dernierReleve = millis() - 1000;
}


// ===================================
// 15. PROGRAMME PRINCIPAL
// ===================================



// Anti-rebond independant pour les trois boutons.
int lireBoutonStable(byte pin, byte index) {
  static byte brut[3]={HIGH,HIGH,HIGH}, stable[3]={HIGH,HIGH,HIGH};
  static unsigned long change[3]={0,0,0};
  byte lecture=digitalRead(pin); unsigned long t=millis();
  if(lecture!=brut[index]) {brut[index]=lecture; change[index]=t;}
  if(t-change[index]>=25) stable[index]=brut[index];
  return stable[index];
}

void loop() {


  unsigned long maintenant = millis();


  // ---------------------------------
  // A. LECTURE DES BOUTONS
  // ---------------------------------


  int etatChaud = lireBoutonStable(boutonChaud,0);
  int etatFroid = lireBoutonStable(boutonFroid,1);
  int etatBien  = lireBoutonStable(boutonBien,2);


  bool appuiChaud = etatChaud == LOW && ancienChaud == HIGH;
  bool appuiFroid = etatFroid == LOW && ancienFroid == HIGH;
  bool appuiBien  = etatBien  == LOW && ancienBien  == HIGH;


  int nbBoutons = (etatChaud == LOW) + (etatFroid == LOW) + (etatBien == LOW);
  bool combinaison = nbBoutons >= 2;


  bool comboNuit = etatFroid == LOW && etatBien == LOW && etatChaud == HIGH;
  bool comboJeu  = etatBien == LOW && etatChaud == LOW && etatFroid == HIGH;


  bool comboEmo = etatFroid == LOW && etatChaud == LOW && etatBien == HIGH;
  if (comboEmo && !modeJeu && !modeNuit && !modeEmotions && !bilanActif && !conseilMatinActif) {
    if (!debutComboEmo) debutComboEmo=maintenant;
    if (maintenant-debutComboEmo>=2000) entrerEmo();
  } else if (!comboEmo) debutComboEmo=0;

  // Une combinaison annule les appuis simples en attente
  if (combinaison) {
    chaudEnAttente = false;
    froidEnAttente = false;
    bienEnAttente = false;
  }


  // ---------------------------------
  // B. ACTIVATION / DESACTIVATION NUIT (BLEU + JAUNE 3 s)
  // ---------------------------------


  if (comboNuit && !modeJeu && !modeEmotions) {


    if (debutAppuiNuit == 0) debutAppuiNuit = maintenant;


    if (!combinaisonUtilisee &&
        maintenant - debutAppuiNuit >= dureeAppuiNuit) {


      combinaisonUtilisee = true;
      messageActif = false;
      alerteActive = false;
      bilanActif = false;
      conseilMatinActif = false;


      if (!modeNuit) {
        noTone(buzzer);
        eteindreVentilateur();
        modeNuit = true;


        temperatureMaxNuit = -100;
        humiditeMaxNuit = -1;
        mesuresNuitValides = false;
        dernierReleve = maintenant - intervalleNuit;


        afficherMessage(F("Mode nuit"), F("Active"));
        delay(1000);
        lcd.clear();
      }
      else {
        modeNuit = false;
        sonReveil();


        bilanActif = true;
        debutMessage = millis();
        dernierReleve = millis() - 1000;
        afficherBilan();
      }
    }
  }
  else {
    debutAppuiNuit = 0;
    combinaisonUtilisee = false;
  }


  // ---------------------------------
  // B2. ENTREE DANS LE MODE JEU (JAUNE + ROUGE 2 s)
  // ---------------------------------


  if (comboJeu && !modeJeu && !modeNuit && !modeEmotions &&
      !bilanActif && !conseilMatinActif) {


    if (debutAppuiJeu == 0) debutAppuiJeu = maintenant;


    if (!combinaisonJeuUtilisee &&
        maintenant - debutAppuiJeu >= dureeAppuiJeu) {


      combinaisonJeuUtilisee = true;


      bool forteChaleurMaintenant =
        temperature >= seuilChaleur ||
        (temperature >= seuilChaleurHumide && humidite >= seuilHumidite);


      if (forteChaleurMaintenant && mesuresValides) {
        // La securite passe avant le jeu
        afficherMessage(F("Trop chaud pour"), F("jouer. Au frais!"));
        messageActif = true;
        debutMessage = millis();
      } else {
        entrerModeJeu();
      }
    }
  }
  else if (!comboJeu) {
    debutAppuiJeu = 0;
    combinaisonJeuUtilisee = false;
  }


  // ---------------------------------
  // C. LECTURE DU CAPTEUR
  // ---------------------------------


  unsigned long intervalle = modeNuit ? intervalleNuit : 1000;
  maintenant = millis();


  if (maintenant - dernierReleve >= intervalle) {


    dernierReleve = maintenant;


    float t = capteur.readTemperature();
    float h = capteur.readHumidity();


    if (!isnan(t) && !isnan(h)) {
      temperature = t;
      humidite = h;
      mesuresValides = true;


      if (modeNuit) {
        if (!mesuresNuitValides) {
          temperatureMaxNuit = temperature;
          humiditeMaxNuit = humidite;
          mesuresNuitValides = true;
        } else {
          if (temperature > temperatureMaxNuit) temperatureMaxNuit = temperature;
          if (humidite > humiditeMaxNuit) humiditeMaxNuit = humidite;
        }
      }


      Serial.print(F("Temperature : "));
      Serial.print(temperature);
      Serial.print(F(" C | Humidite : "));
      Serial.println(humidite);
    }
    else {
      mesuresValides = false;
      if (!modeNuit && !modeJeu && !modeEmotions && !bilanActif && !conseilMatinActif) {
        afficherMessage(F("Erreur mesure"), F(""));
      }
    }
  }


  // Arret automatique du ventilateur
  if (ventilateurAllume && maintenant - debutVentilateur >= dureeVentilateur) {
    eteindreVentilateur();
  }


  // Apres le jeu "pluie", on laisse 1 min au capteur pour revenir
  // a la normale (le souffle est chaud et humide)
  if (soufflePasse && maintenant - finSouffle >= recuperationCapteur) {
    soufflePasse = false;
  }


  // ---------------------------------
  // D. MODE JEU
  // ---------------------------------


  if (modeEmotions) {
    bool danger = mesuresValides && (temperature >= 35.0 || (!soufflePasse && (temperature >= seuilChaleur || (temperature >= seuilChaleurHumide && humidite >= seuilHumidite))));
    // Alerte visuelle prioritaire, sans effacer le choix de l'enfant.
    if (danger) {
      if (!alerteEmo) { afficherMessage(F("Il fait chaud !"), F("Vois un adulte!")); alerteEmo=true; }
      if (etatChaud==LOW && !attendreRelacheEmo) {
        if (!rougeEmo) {rougeEmo=true; debutRougeEmo=maintenant;}
        if (maintenant-debutRougeEmo>=1500) {quitterEmo();}
      } else rougeEmo=false;
      if (!nbBoutons) attendreRelacheEmo=false;
    } else {
      if (alerteEmo) {alerteEmo=false; rougeEmo=false; afficherEmo(); attendreRelacheEmo=true;}
      gererEmo(maintenant,appuiFroid,appuiBien,etatChaud,nbBoutons);
    }
    ancienChaud=etatChaud; ancienFroid=etatFroid; ancienBien=etatBien;
    return;
  }

  if (modeJeu) {


    // Securite : forte chaleur pendant le quiz -> on arrete le jeu
    // (pas pendant "pluie" : c'est le souffle qui rechauffe le capteur)
    bool forteChaleurJeu = !soufflePasse &&
      (temperature >= seuilChaleur ||
       (temperature >= seuilChaleurHumide && humidite >= seuilHumidite));


    bool jeuPluie = etape == PLUIE_INTRO || etape == PLUIE_JEU || etape == PLUIE_FIN;


    if (mesuresValides && ((forteChaleurJeu && !jeuPluie) || temperature >= 35.0)) {
      modeJeu = false;
      restaurerDessins();
      derniereAlerte = maintenant - intervalleAlerte;  // alerte tout de suite
      lcd.clear();
    } else {
      if (attendreRelacheJeu) {
        if (nbBoutons == 0) attendreRelacheJeu = false;
      } else gererJeu(maintenant, appuiFroid, appuiBien, appuiChaud);
    }


    ancienChaud = etatChaud;
    ancienFroid = etatFroid;
    ancienBien = etatBien;
    return;
  }


  // ---------------------------------
  // E. PENDANT LA NUIT
  // ---------------------------------


  if (modeNuit) {
    ancienChaud = etatChaud;
    ancienFroid = etatFroid;
    ancienBien = etatBien;
    return;
  }


  // ---------------------------------
  // F. BILAN AU REVEIL
  // ---------------------------------


  if (bilanActif) {
    if (maintenant - debutMessage >= dureeBilan) {
      bilanActif = false;
      conseilMatinActif = true;
      debutConseilMatin = maintenant;
      afficherConseilMatin();
    } else {
      ancienChaud = etatChaud;
      ancienFroid = etatFroid;
      ancienBien = etatBien;
      return;
    }
  }


  // ---------------------------------
  // G. CONSEIL PERSONNALISE DU MATIN
  // ---------------------------------


  if (conseilMatinActif) {
    if (maintenant - debutConseilMatin >= dureeConseilMatin) {
      conseilMatinActif = false;
      lcd.clear();
    } else {
      ancienChaud = etatChaud;
      ancienFroid = etatFroid;
      ancienBien = etatBien;
      return;
    }
  }


  if (!mesuresValides) {
    ancienChaud = etatChaud;
    ancienFroid = etatFroid;
    ancienBien = etatBien;
    return;
  }


  // ---------------------------------
  // H. APPUIS SIMPLES (avec attente de 300 ms)
  // ---------------------------------


  if (!combinaison && appuiChaud) { chaudEnAttente = true; debutAttenteChaud = maintenant; }
  if (!combinaison && appuiFroid) { froidEnAttente = true; debutAttenteFroid = maintenant; }
  if (!combinaison && appuiBien)  { bienEnAttente  = true; debutAttenteBien  = maintenant; }


  bool declencherChaud = !combinaison && chaudEnAttente &&
    maintenant - debutAttenteChaud >= attenteCombinaison;
  bool declencherFroid = !combinaison && froidEnAttente &&
    maintenant - debutAttenteFroid >= attenteCombinaison;
  bool declencherBien = !combinaison && bienEnAttente &&
    maintenant - debutAttenteBien >= attenteCombinaison;


  // ---- BOUTON ROUGE : J'AI CHAUD ----
  if (declencherChaud) {
    chaudEnAttente = false;


    // Compter les appuis rapides
    if (compteurChaud == 0 || maintenant - debutSerieChaud > fenetreAppuisChaud) {
      compteurChaud = 0;
      debutSerieChaud = maintenant;
    }
    compteurChaud++;


    if (compteurChaud >= 3) {
      compteurChaud = 0;
      afficherMessage(F("Va voir un"), F("adulte, stp !"));
    }
    else if (temperature >= 30.0 && humidite >= seuilHumidite) {
      afficherMessage(F("Chaud et humide"), F("Vois un adulte!"));
    }
    else if (temperature >= 30.0) {
      afficherMessage(F("Tu as chaud ?"), F("Vois un adulte!"));
    }
    else if (temperature >= 26.0 && humidite >= seuilHumidite) {
      afficherMessage(F("Chaud et humide"), F("Previens adulte"));
    }
    else if (temperature >= 26.0) {
      afficherMessage(F("Tu as chaud ?"), F("Va au frais !"));
    }
    else {
      afficherMessage(F("Tu as chaud ?"), F("Bois de l'eau !"));
    }


    sonChaud();
    allumerVentilateur();
    messageActif = true;
    alerteActive = false;
    debutMessage = millis();
  }


  // ---- BOUTON BLEU : J'AI FROID ----
  else if (declencherFroid) {
    froidEnAttente = false;
    afficherMessage(F("Tu as froid ?"), F("Mets un pull !"));
    sonFroid();
    eteindreVentilateur();
    messageActif = true;
    alerteActive = false;
    debutMessage = millis();
  }


  // ---- BOUTON JAUNE : JE SUIS BIEN ----
  else if (declencherBien) {
    bienEnAttente = false;
    lcd.clear();
    lcd.print(F("Tu te sens bien"));
    lcd.setCursor(0, 1);
    lcd.print(F("Super ! "));
    lcd.write(ICONE_SOURIRE);
    sonBien();
    messageActif = true;
    alerteActive = false;
    debutMessage = millis();
  }


  ancienChaud = etatChaud;
  ancienFroid = etatFroid;
  ancienBien = etatBien;


  maintenant = millis();


  // ---------------------------------
  // I. FIN DU CONSEIL
  // ---------------------------------


  if (messageActif && maintenant - debutMessage >= dureeConseil) {
    messageActif = false;
    lcd.clear();
  }


  // ---------------------------------
  // J. DETECTION DE CHALEUR
  // ---------------------------------


  bool forteChaleur = temperature >= 35.0 || (!soufflePasse &&
    (temperature >= seuilChaleur ||
     (temperature >= seuilChaleurHumide && humidite >= seuilHumidite)));


  if (forteChaleur && !chaleurPrecedente) {
    derniereAlerte = maintenant - intervalleAlerte;
  }
  chaleurPrecedente = forteChaleur;


  // ---------------------------------
  // K. ALERTES AUTOMATIQUES
  // ---------------------------------


  if (forteChaleur && !messageActif && !alerteActive &&
      maintenant - derniereAlerte >= intervalleAlerte) {


    if (temperature >= seuilChaleurHumide && humidite >= seuilHumidite) {
      afficherMessage(F("Chaud et humide"), F("Vois un adulte!"));
    } else {
      afficherMessage(F("Il fait chaud !"), F("Vois un adulte!"));
    }


    allumerVentilateur();
    alerteActive = true;
    debutMessage = maintenant;
    derniereAlerte = maintenant;
  }


  // ---------------------------------
  // L. FIN DE L'ALERTE
  // ---------------------------------


  if (alerteActive && maintenant - debutMessage >= dureeAlerte) {
    alerteActive = false;
    lcd.clear();
  }


  // ---------------------------------
  // M. AFFICHAGE NORMAL
  // ---------------------------------


  if (!messageActif && !alerteActive) {
    afficherMesures();
  }
}
