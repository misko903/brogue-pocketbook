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
    char next[16];
    langNext(argv[1], next, sizeof next);
    if (strcmp(next, "en")) { printf("FAIL next %s\n", next); failures++; }
    char s[] = "ťah";
    langCapital(s);
    if (strcmp(s, "Ťah")) { puts("FAIL capital"); failures++; }
    puts(failures ? "lang: FAILED" : "lang: ok");
    return failures != 0;
}
