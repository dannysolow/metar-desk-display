#include "quotes.h"

/* One per day, in this order. Named quotes are public domain: Wilbur Wright's letter to
 * Octave Chanute (May 13, 1900) and "Some Aeronautical Experiments" (1901), Tennyson's
 * "Locksley Hall", and the King James Bible. Sayings with no known author are credited as
 * such, not to whoever they are usually pinned on. */
#define SAYING "Pilots\xE2\x80\x99 saying"

static const quote_t QUOTES[] = {
    { "Takeoffs are optional. Landings are mandatory.",
      SAYING },
    { "It is possible to fly without motors, but not without knowledge and skill.",
      "Wilbur Wright, 1900" },
    { "There are old pilots and there are bold pilots, but there are no old, bold pilots.",
      SAYING },
    { "They shall mount up with wings as eagles.",
      "Isaiah 40:31" },
    { "If you push the stick forward, the houses get bigger.",
      SAYING },
    { "If you are looking for perfect safety, you will do well to sit on a fence and watch the birds.",
      "Wilbur Wright, 1901" },
    { "Aviate, navigate, communicate. In that order.",
      SAYING },
    { "Any landing you can walk away from is a good one.",
      SAYING },
    { "For some years I have been afflicted with the belief that flight is possible to man.",
      "Wilbur Wright, 1900" },
    { "Speed is life. Altitude is life insurance.",
      SAYING },
    { "Nothing is as useless as the runway behind you.",
      SAYING },
    { "Pilots of the purple twilight, dropping down with costly bales.",
      "Alfred, Lord Tennyson, 1842" },
    { "Airspeed, altitude or brains: you always need at least two.",
      SAYING },
    { "It\xE2\x80\x99" "s better to be down here wishing you were up there than up there wishing you were down here.",
      SAYING },
    { "The propeller is just a big fan that keeps the pilot cool.",
      SAYING },
    { "Good judgment comes from experience, and experience comes from bad judgment.",
      SAYING },
    { "Keep the shiny side up and the greasy side down.",
      SAYING },
    { "Flying is the second greatest thrill. Landing is the first.",
      SAYING },
    { "Fuel is limited. Gravity is forever.",
      SAYING },
    { "It\xE2\x80\x99" "s best to keep the pointed end going forward as much as possible.",
      SAYING },
};

#define N ((int)(sizeof QUOTES / sizeof QUOTES[0]))

int quotes_count(void) { return N; }

const quote_t *quote_get(int index) { return &QUOTES[index]; }

const quote_t *quote_for(time_t now)
{
    struct tm tm;
    localtime_r(&now, &tm);
    /* Days since 2000 by local date, so the pick changes at midnight. */
    long days = (tm.tm_year - 100) * 365L + (tm.tm_year - 97) / 4 + tm.tm_yday;
    return &QUOTES[days % N];
}
