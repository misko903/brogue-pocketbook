// The translation of whole sentences, and that every line of a dictionary has the right form.
#include <stdio.h>
#include <string.h>

#include "lang.h"

static int failures;
static void is(const char *english, const char *expected) {
    const char *t = tr(english);
    if (!strcmp(t, expected)) return;
    printf("FAIL %s\n  is       %s\n  expected %s\n", english, t, expected);
    failures++;
}

int main(int argc, char **argv) {
    if (argc < 2) return 2;
    is("you hit the goblin", "you hit the goblin");
    if (!langLoad(argv[1], "sk") || langLoad(argv[1], "../sk")) { puts("FAIL loading"); return 1; }
    if (!langLoad(argv[1], "sk") || strcmp(langName(), "Slovenčina")) { puts("FAIL name"); return 1; }
    is("you hit the goblin conjurer", "zasahuješ goblinského zaklínača");
    is("The goblin conjurer slashes you", "Goblinský zaklínač ťa seká");
    is("the rat bites you but does no damage", "potkan ťa hryzie, no bez zranenia");
    is("you now have 3 scrolls of teleportation (c).", "máš 3 zvitky premiestnenia.");
    is("you now have 5 pink potions (c).", "máš 5 ružových elixírov.");
    is("you now have a scroll entitled \"glorp nur\" (e).", "máš zvitok „glorp nur“.");
    is(" a) *leather armor [3]<10> (worn)", " a) *kožené brnenie [3]<10> (nosíš)");
    is("\x19\x50\x50\x50Quit and abandon game  ", "\x19\x50\x50\x50Skončiť a zahodiť hru  ");
    is("The goblin flies, moves quickly, and is immune to fire.", "Goblin: lieta, rýchlo sa pohybuje, je odolný voči ohňu.");
    is("qwerty asdf", "qwerty asdf");
    is(" a}* +0 leather armor [3]<10> (worn)", " a}* +0 kožené brnenie [3]<10> (nosíš)");
    // a pattern with a free text does not swallow the sentences behind it
    is("Your staff of firebolt (b) will not harm the phoenix.\n     Your staff of lightning (f) will hit the phoenix for between 50% and 150% of its current health.",
       "Palica ohňa (b) tomuto tvorovi neublíži.\n     Palica blesku (f) mu zásahom uberie 50 až 150 % zdravia.");
    is("Killed by a goblin on depth 6 with 119 gold.", "Príčina smrti: goblin, hĺbka 6, zlato 119.");
    is("the goblin hits you", "goblin ťa zasahuje");
    is("the arrow turret shoots an arrow", "šípová veža strieľa šíp");
    is("you are standing over a dagger on the ground.", "pod sebou máš dýku.");
    is("(It must have been a potion of darkness.)", "(Musí to byť elixír tmy.)");
    Language list[16];
    const int count = langList(argv[1], list, 16);
    if (count != 6 || strcmp(list[0].name, "Čeština") || strcmp(list[2].code, "en")) { puts("FAIL list"); failures++; }
    // articles, their forms, the place of adjectives and wood as an adjective
    if (!langLoad(argv[1], "de")) { puts("FAIL de"); failures++; }
    is("you see the ogre shaman", "du bemerkst den Ogerschamanen");
    is("you now have 3 scarlet potions (d).", "du hast jetzt 3 scharlachrote Tränke.");
    is("you now have a teak staff (e).", "du hast jetzt einen Stab aus Teak.");
    is("the goblin hits you", "der Goblin trifft dich");
    is("the salamander whips you", "der Salamander peitscht dich");
    is("Burned to death on depth 1.", "Verbrannt, Ebene 1.");
    if (!langLoad(argv[1], "cs")) { puts("FAIL cs"); failures++; }
    is("you now have 5 pink potions (c).", "máš 5 růžových lektvarů.");
    is("the monkey bites you", "opice tě kouše");
    is("the salamander whips you", "mlok tě šlehá");
    if (!langLoad(argv[1], "fr")) { puts("FAIL fr"); failures++; }
    is("you see an eel.", "vous voyez une anguille.");
    is("the eel bites you", "l'anguille vous mord");
    is("the goblin hits you", "le gobelin vous touche");
    is("you now have a +2 guardian charm (ready) (i).", "vous avez un +2 talisman de gardien.");
    is("you now have 3 brown potions (d).", "vous avez 3 potions brunes.");
    is("you now have a maple staff (e).", "vous avez un bâton d'érable.");
    if (!langLoad(argv[1], "es")) { puts("FAIL es"); failures++; }
    is("you see a downward staircase.", "ves unas escaleras de bajada.");
    is("the arrow turret shoots an arrow", "la torreta de flechas dispara una flecha");
    is("you now have 3 black potions (d).", "tienes 3 pociones negras.");
    is("the monkey stole your scroll of teleportation!", "¡el mono te roba tu pergamino de teletransporte!");
    char s[] = "ťah";
    langCapital(s);
    if (strcmp(s, "Ťah")) { puts("FAIL capital"); failures++; }
    puts(failures ? "lang: FAILED" : "lang: ok");
    return failures != 0;
}
