#ifndef HOMM3_HEROID_H
#define HOMM3_HEROID_H

// The hero-id domain: m_id and m_portrait of a hero, the index of the hero
// traits table (akHeroTraits) and of the game's and the map's per-hero
// tables. The game's 0xff in a file is eHeroNone.
//
// Dreamcast's CodeView enum 0x1d96 is THeroID; Loki h3maped mangles the
// same name as the enum 7THeroID (TGameMap::isHeroOnMap(THeroID),
// THero::TClassTraits(const TObjectType&, THeroID, TTownType)). Dreamcast
// supplies the enumerators eHeroNone and the 128 RoE heroes, with
// eHeroCatherine = 128, eHeroGeneralKendal = 129, kNumHeroes = 128 and
// kNumHeroBios = 130 after them. Complete renumbers: it appends its later
// heroes (below, past Tiva), moves Catherine to 146 and counts all 156.
//
// The Dreamcast build's roster is not Complete's at 21 ids. By NH3API's
// Complete roster, 0..3 are Orrin, Valeska, Edric and Sylvia, 10 Cuthbert
// (Dreamcast's 3), 11 Adelaide, 15 Caitlin, 25 Uland, 28 Malcom, 34
// Josephine, 39 Iona, 52 Octavia and 68 Tamika; 18/30 (Jenova, Alagar),
// 23/26 (Kyrre, Elleshar) and 110/114 (Oris, Wystan) are swapped; 49 is
// Rashka (Dreamcast's 57) and 57 Xyron (Dreamcast's 52). 6, 35 and 48 differ
// only in spelling (Christian, Neela, Fiona). An enumerator keeps its
// Dreamcast name; the hero a Complete id shows is the traits table's row.
//
// No Loki container holds hero ids (its sets hold unsigned proto numbers);
// retail's hero-id sets, map and vectors take THeroID elements, as a
// THeroID local or member binds their const element references without a
// converted temporary (an int element set adds one at each insert: hero
// identity page OnInitDialog 99.88 -> 89.81, placeholder dialog 100 ->
// 98.71, the map's placeholder bookkeeping and save likewise).
enum THeroID {
    eHeroNone = -1,
    eHeroGier = 0,
    eHeroRislav = 1,
    eHeroDesslock = 2,
    eHeroCuthbert = 3,
    eHeroLordHaart = 4,
    eHeroSorsha = 5,
    eHeroSirChristian = 6,
    eHeroTyris = 7,
    eHeroRion = 8,
    eHeroAdela = 9,
    eHeroHester = 10,
    eHeroGaldwyn = 11,
    eHeroIngham = 12,
    eHeroSanya = 13,
    eHeroLoynis = 14,
    eHeroEngle = 15,
    eHeroMephala = 16,
    eHeroUfretin = 17,
    eHeroAlagar = 18,
    eHeroRyland = 19,
    eHeroThorgrim = 20,
    eHeroIvor = 21,
    eHeroClancy = 22,
    eHeroElleshar = 23,
    eHeroCoronius = 24,
    eHeroClova = 25,
    eHeroKyrre = 26,
    eHeroGem = 27,
    eHeroKyriell = 28,
    eHeroMelodia = 29,
    eHeroJenova = 30,
    eHeroAeris = 31,
    eHeroPiquedram = 32,
    eHeroThane = 33,
    eHeroRugard = 34,
    eHeroNeelam = 35,
    eHeroTorosar = 36,
    eHeroFafner = 37,
    eHeroRissa = 38,
    eHeroKhem = 39,
    eHeroAstral = 40,
    eHeroHalon = 41,
    eHeroSerena = 42,
    eHeroDaremyth = 43,
    eHeroTheodorus = 44,
    eHeroSolmyr = 45,
    eHeroCyra = 46,
    eHeroAine = 47,
    eHeroFion = 48,
    eHeroAragorn = 49,
    eHeroMarius = 50,
    eHeroIgnatius = 51,
    eHeroXyron = 52,
    eHeroCalh = 53,
    eHeroPyre = 54,
    eHeroNymus = 55,
    eHeroAyden = 56,
    eHeroRashka = 57,
    eHeroAxsis = 58,
    eHeroOlema = 59,
    eHeroCalid = 60,
    eHeroAsh = 61,
    eHeroZydar = 62,
    eHeroXarfax = 63,
    eHeroStraker = 64,
    eHeroVokial = 65,
    eHeroMoandor = 66,
    eHeroCharna = 67,
    eHeroSkullreaver = 68,
    eHeroIsra = 69,
    eHeroClavius = 70,
    eHeroGalThran = 71,
    eHeroSeptienna = 72,
    eHeroAislinn = 73,
    eHeroSandro = 74,
    eHeroNimbus = 75,
    eHeroThant = 76,
    eHeroXsi = 77,
    eHeroViDomina = 78,
    eHeroNagash = 79,
    eHeroLorelei = 80,
    eHeroArlach = 81,
    eHeroDace = 82,
    eHeroAjit = 83,
    eHeroDamacon = 84,
    eHeroGunnar = 85,
    eHeroSynca = 86,
    eHeroShakti = 87,
    eHeroAlamar = 88,
    eHeroJaegar = 89,
    eHeroMalekith = 90,
    eHeroJeddite = 91,
    eHeroGeon = 92,
    eHeroDeemer = 93,
    eHeroSephinroth = 94,
    eHeroDarkstorn = 95,
    eHeroYog = 96,
    eHeroGurnisson = 97,
    eHeroJabarkas = 98,
    eHeroShiva = 99,
    eHeroGretchin = 100,
    eHeroKrellion = 101,
    eHeroCragHack = 102,
    eHeroTyraxor = 103,
    eHeroGird = 104,
    eHeroVey = 105,
    eHeroDessa = 106,
    eHeroTerek = 107,
    eHeroZubin = 108,
    eHeroGundula = 109,
    eHeroWystan = 110,
    eHeroSaurug = 111,
    eHeroBron = 112,
    eHeroDrakon = 113,
    eHeroOris = 114,
    eHeroTazar = 115,
    eHeroAlkin = 116,
    eHeroKorbac = 117,
    eHeroGerwulf = 118,
    eHeroBroghild = 119,
    eHeroMirlanda = 120,
    eHeroRosic = 121,
    eHeroVoy = 122,
    eHeroVerdish = 123,
    eHeroMerist = 124,
    eHeroStyg = 125,
    eHeroAndra = 126,
    eHeroTiva = 127,
    // Complete's heroes past the Dreamcast roster, which ends at Tiva
    // (127) and numbers its two campaign heroes 128 and 129. The names are
    // NH3API's (core/hero_enums.hpp, HERO_PASIS .. HERO_XERON) in the
    // roster's style; eHeroCatherine is the Dreamcast spelling at Complete's
    // number. The Conflux heroes:
    eHeroPasis = 128,
    eHeroThunar = 129,
    eHeroIgnissa = 130,
    eHeroLacus = 131,
    eHeroMonere = 132,
    eHeroErdamon = 133,
    eHeroFiur = 134,
    eHeroKalt = 135,
    eHeroLuna = 136,
    eHeroBrissa = 137,
    eHeroCiele = 138,
    eHeroLabetha = 139,
    eHeroInteus = 140,
    eHeroAenain = 141,
    eHeroGelare = 142,
    eHeroGrindan = 143,
    // The campaign heroes.
    eHeroSirMullich = 144,
    eHeroAdrienne = 145,
    eHeroCatherine = 146,
    eHeroDracon = 147,
    eHeroGelu = 148,
    eHeroKilgor = 149,
    eHeroLordHaartLich = 150,
    eHeroMutare = 151,
    eHeroRoland = 152,
    eHeroMutareDrake = 153,
    eHeroBoragus = 154,
    eHeroXeron = 155,
    kNumHeroes = 156,
    // RoE map and save hero masks stop before the Conflux roster.
    kNumRoEHeroes = eHeroPasis
};

#endif  /* HOMM3_HEROID_H */
