#include "quotes.h"

/* Named quotes are checked against the source given. Traditional sayings with no known
 * author are credited as such, not to whoever they are usually pinned on. */
static const quote_t QUOTES[] = {
    { "Takeoffs are optional. Landings are mandatory.", "Pilots\xE2\x80\x99 saying" },
    /* Letter to Octave Chanute, May 13, 1900 */
    { "It is possible to fly without motors, but not without knowledge and skill.", "Wilbur Wright, 1900" },
    { "There are old pilots and there are bold pilots, but there are no old, bold pilots.",
      "Pilots\xE2\x80\x99 saying" },
    { "Aviate, navigate, communicate. In that order.", "Pilots\xE2\x80\x99 saying" },
    { "Any landing you can walk away from is a good one.", "Pilots\xE2\x80\x99 saying" },
    { "Nothing is as useless as the runway behind you.", "Pilots\xE2\x80\x99 saying" },
    { "It\xE2\x80\x99s better to be down here wishing you were up there than up there wishing you were down here.",
      "Pilots\xE2\x80\x99 saying" },
};

#define N ((int)(sizeof QUOTES / sizeof QUOTES[0]))

int quotes_count(void) { return N; }

const quote_t *quote_get(unsigned index) { return &QUOTES[index % N]; }
