# Adding a language

The engine stays English and so do the saved games; texts are translated when they are shown (`src/lang.c`).
A language is one file `assets/lang/<code>.lang` in UTF-8, where `<code>` has two letters like the language of the reader.
`sk.lang` is the example. The first line is `# ` and the name of the language in itself. Lines are
`English<TAB>translation`, `\n` is a line break, texts without a translation stay English.

| Section | What it holds |
|---|---|
| `[text]` | whole sentences and labels; the line `""` gives the quotation marks, divided by a bar |
| `[patterns]` | sentences with changing parts, the longer ones first |
| `[nouns]` | things and creatures: gender; nominative; genitive; accusative; plural nominative; genitive; accusative |
| `[adj]` | adjectives: animate, masculine, feminine, neuter and plural divided by bars, each with three cases |
| `[kinds]` | what stands behind "scroll of", in the genitive |
| `[verbs]`, `[words]` | attacks ("bites") and what somebody is doing ("sleeping") |
| `[phrases]` | abilities ("moves quickly") |
| `[tails]`, `[clauses]` | notes behind an item ("(worn)") and ends of sentences (", but does no damage") |
| `[articles]` | only for languages with articles, see below |
| `[rules]` | `numbers<TAB>two`: only one and many; `adjectives<TAB>after`: they stand behind the noun |
| `[joins]` | replacements at the end, whole words only: ` de el` by ` del` |

Genders: `a` animate masculine, `m` masculine, `f` feminine, `n` neuter, `p` only plural, `pf` only plural and
feminine where it matters. Empty forms are the same as the nominative.

In the English side of a pattern: `{n}` a noun phrase with its article, number and notes, `{d}` a number, `{j}` an adjective,
`{k}` a kind, `{v}` a verb, `{w}` a word, `{p}` and `{l}` one or more phrases, `{t}` a text translated by itself, `{r}` anything,
`<a|b|>` alternatives, the last one here empty.

In the translation: `{1}` the first part, `{1a}` its accusative, `{1g}` its genitive, `{1f}` the feminine of an adjective,
`{1:he|she|it|they}` a word by its gender, `{2#one|few|many}` a word by the number.

`{1t}` `{1i}` `{1y}` `{1b}` put "the", "a", "your" or no article in front, whatever the English text has, also together with
a case: `{1ya}`. For an adjective `{1b}` is the form that stands alone.

**Articles.** The keys are `the`, `a` and `your`; the forms are divided like those of adjectives (feminine plural is the sixth)
and keep their space at the end: `der ;dem ;den |...`; the line ends with a bar. With `'` behind the key (`the'`) they
belong to nouns with `'` behind the gender (`f';...`): l'arme, el arma. The middle case is the genitive or, as in German,
the dative; it is whatever `{1g}` asks for.

**Adjectives.** `<` in front puts one before the noun and `>` behind it (`>de teck`). When the form depends on the article,
sets are divided by slashes: with the / with a and your / without / standing alone.

The label `Menu` has to begin with `Men`: the bar finds the button of the game by it. Numbers follow the Slavic rule
(1, 2-4, 5 and more) unless `[rules]` says `two`.

Check: `BP_LANG=<code> BP_MISSING=1 build/host assets SAVES "x x i m" PICTURES` plays, writes pictures and prints
every text without a translation.
