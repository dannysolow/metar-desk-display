#include "quotes.h"

/* Real quotes only, each with the person or publication it comes from. The comment above a
 * quote is its source. Most were found in, and checked against, the sourced collection at
 * aviationquotations.com; do not add one that has no traceable source. Some are a complete
 * sentence taken from a longer passage. */

/* Shown one a day, in this order, over and over. */
static const quote_t QUOTES[] = {
    /* Sport Aviation, June 2014 */
    { "If you are bored flying, your standards are too low.", "Lauran Paine Jr., 2014" },
    /* The Spirit of St. Louis, 1953 */
    { "Sometimes, the world from above seems too beautiful, too wonderful, too distant for human eyes to see.", "Charles Lindbergh, 1953" },
    /* Letter to nephew Jimmy, April 1943 */
    { "Just remember always that flying is fine, and it gets better but you\xE2\x80\x99ve got to stay alive to enjoy it.", "William Faulkner, 1943" },
    /* Woman Into Space, 1963 */
    { "Even before the old Taylorcraft had reached 300 feet, I recognized that the sky would be my home.", "Jerrie Cobb, 1963" },
    /* The Little White Bird, 1902 */
    { "The moment you doubt whether you can fly, you cease for ever to be able to do it.", "J. M. Barrie, 1902" },
    /* AOPA Pilot, February 2003 */
    { "Talking about airplanes is a very pleasant mental disease.", "Sergei Sikorsky, 2003" },
    /* Locksley Hall, 1842 */
    { "Pilots of the purple twilight, dropping down with costly bales.", "Alfred, Lord Tennyson, 1842" },
    /* Flying, June 1993 */
    { "An airplane is a heavy thing even before they put the food on it.", "Dave Barry, 1993" },
    /* Samurai!, foreword, 1956 */
    { "But to fly is just like swimming. You do not forget easily.", "Saburo Sakai, 1956" },
    /* Rules to Fly By, Flying, March 1983 */
    { "A good pilot may be disappointed by his airplane, but it will never surprise him.", "Len Morgan, 1983" },
    /* Some Aeronautical Experiments, Western Society of Engineers, 18 September 1901 */
    { "If you are looking for perfect safety, you will do well to sit on a fence and watch the birds.", "Wilbur Wright, 1901" },
    /* c. 1896, quoted by Herbert N. Casson, The American Magazine, 1906 */
    { "Whoever would master the air must learn to imitate the bird\xE2\x80\x99s dexterity.", "Otto Lilienthal" },
    /* The Cannibal Queen, 1993 */
    { "Mistakes are inevitable in aviation, especially when one is still learning new things.", "Stephen Coonts, 1993" },
    /* King James Version */
    { "They shall mount up with wings as eagles.", "Isaiah 40:31" },
    /* West with the Night, 1942 */
    { "Harmony comes gradually to a pilot and his plane.", "Beryl Markham, 1942" },
    /* The New York Times, 22 April 1931 */
    { "Like a great graceful bird sailing through the illimitable skies.", "Helen Keller, 1931" },
    /* The History of the War in the Air 1914-1918, 1922 */
    { "The engine is the heart of an aeroplane, but the pilot is its soul.", "Sir Walter A. Raleigh, 1922" },
    /* The Fun of It, 1932 */
    { "It doesn\xE2\x80\x99t take any more prowess to be a super-flyer than it does to be a super something else.", "Amelia Earhart, 1932" },
    /* The Air Man, 1917 */
    { "Any one who has common-sense and patience may learn to fly.", "Francis A. Collins, 1917" },
    /* Lockheed SR-71: The Secret Missions Exposed, 1993 */
    { "You\xE2\x80\x99ve never been lost until you\xE2\x80\x99ve been lost at Mach 3.", "Paul F. Crickmore, 1993" },
    /* Gull Ability, Flying, June 1997 */
    { "They do not conquer the air; they romance it.", "Peter Garrison, 1997" },
    /* Flying Is Changing Women, Pictorial Review, June 1930 */
    { "When I see an airplane flying I just ache all over to be up there.", "Margery Brown, 1930" },
    /* The Atlantic Monthly, July 1945 */
    { "Once you have learned to fly your plane, it is far less fatiguing to fly than it is to drive a car.", "William T. Piper, 1945" },
    /* The Kettering Digest, 1956 */
    { "The Wright brothers flew through the smoke screen of impossibility.", "Charles Kettering" },
    /* On her pilot license, 8 March 1910; quoted in Women Aviators, 2009 */
    { "Flying is the best possible thing for women.", "Raymonde de Laroche, 1910" },
    /* BBC interview, 23 April 2013 */
    { "I\xE2\x80\x99m the king of the castle up here.", "Eric \xE2\x80\x9CWinkle\xE2\x80\x9D Brown, 2013" },
    /* Hour of Gold, Hour of Lead, introduction, 1973 */
    { "Flying was a very tangible freedom.", "Anne Morrow Lindbergh, 1973" },
    /* Letter to Octave Chanute, 13 May 1900 */
    { "For some years I have been afflicted with the belief that flight is possible to man.", "Wilbur Wright, 1900" },
    /* West with the Night, 1942 */
    { "I learned what every dreaming child needs to know: that no horizon is so far that you cannot get above it or beyond it.", "Beryl Markham, 1942" },
    /* Wind, Sand and Stars, 1939 */
    { "A pilot\xE2\x80\x99s business is with the wind, and with the stars, with night, with sand, with the sea.", "Antoine de Saint-Exup\xC3\xA9ry, 1939" },
    /* Air Line Pilot, March 1997 */
    { "There\xE2\x80\x99s a big difference between a pilot and an aviator.", "E. B. Jeppesen, 1997" },
    /* Fate Is the Hunter, 1961 */
    { "Anyone can do the job when things are going right. In this business we play for keeps.", "Ernest K. Gann, 1961" },
    /* The Spirit of St. Louis, 1953 */
    { "Trees become bushes; barns, toys; cows turn into rabbits as we climb.", "Charles Lindbergh, 1953" },
    /* The Beauty of Gliding, introduction, 1960 */
    { "The air to a glider pilot is a reality, not a shadow on a screen.", "Philip Wills, 1960" },
    /* Cosmopolitan, August 1932 */
    { "I have flown above and below and through other seas of clouds.", "Amelia Earhart, 1932" },
    /* The Aeronautical Annual, 1896 */
    { "To learn to fly one must learn to balance.", "James Howard Means, 1896" },
    /* Stick and Rudder, 1944 */
    { "Flying is done largely with the imagination.", "Wolfgang Langewiesche, 1944" },
    /* The New York Times, 20 September 2001 */
    { "The desire to reach for the sky runs deep in our human psyche.", "C\xC3\xA9sar Pelli, 2001" },
    /* West with the Night, 1942 */
    { "For all professional pilots there exists a kind of guild, without charter and without by-laws.", "Beryl Markham, 1942" },
    /* North to the Orient, 1935 */
    { "Travelers are always discoverers, especially those who travel by air.", "Anne Morrow Lindbergh, 1935" },
    /* Letter to Octave Chanute, 13 May 1900 */
    { "What is chiefly needed is skill rather than machinery.", "Wilbur Wright, 1900" },
    /* Letter to Horace Lytle, 27 December 1941 */
    { "Learning the secret of flight from a bird was a good deal like learning the secret of magic from a magician.", "Orville Wright, 1941" },
    /* Quoted in Pauline Gower: Pioneering Leader of the Spitfire Women, 2022 */
    { "To be alone in the air at night is to be very much alone indeed.", "Pauline Gower" },
    /* Quoted in Women Know Everything!, 2007 */
    { "In the early days they said I was trying to make a statement, but I was just trying to make a living.", "Bonnie Tiburzi" },
    /* Wind, Sand and Stars, 1939 */
    { "The airplane has unveiled for us the true face of the earth.", "Antoine de Saint-Exup\xC3\xA9ry, 1939" },
    /* Stick and Rudder, 1944 */
    { "Get rid at the outset of the idea that the airplane is only an air-going sort of automobile.", "Wolfgang Langewiesche, 1944" },
    /* Sled Driver, 1992 */
    { "The cockpit was my office.", "Brian Shul, 1992" },
    /* Rules to Fly By, Flying, March 1983 */
    { "The sharpest captains are the easiest to work with.", "Len Morgan, 1983" },
    /* High, Wide, and Frightened, preface, 1938 */
    { "If you have flown, perhaps you can understand the love a pilot develops for flight.", "Louise Thaden, 1938" },
    /* King James Version */
    { "Oh that I had wings like a dove! for then would I fly away, and be at rest.", "Psalm 55:6" },
    /* Ladybirds II, 1993 */
    { "You must learn how to face danger and understand fear, yet not be afraid.", "Betty Skelton, 1993" },
    /* The Spirit of St. Louis, 1953 */
    { "In my profession life itself depends on accuracy.", "Charles Lindbergh, 1953" },
    /* Fate Is the Hunter, 1961 */
    { "You can always tell when a man has lost his soul to flying.", "Ernest K. Gann, 1961" },
    /* Continental Airlines head, quoted in a 2000 book on airline executives */
    { "I\xE2\x80\x99ve never known an industry that can get into people\xE2\x80\x99s blood the way aviation does.", "Robert Six" },
    /* Firebreak, 1991 */
    { "Never fly in the same cockpit with someone braver than you.", "Richard Herman Jr., 1991" },
    /* Remark at a banquet, Le Mans, 24 September 1908 */
    { "I know of only one bird, the parrot, that talks, and he can\xE2\x80\x99t fly very high.", "Wilbur Wright, 1908" },
    /* Jackie Cochran: An Autobiography, 1987 */
    { "They don\xE2\x80\x99t build airplanes that take superhumans to fly them.", "Chuck Yeager, 1987" },
    /* Quoted in John Glenn: Astronaut and Senator, 2000 */
    { "I was sold on flying as soon as I had a taste for it.", "John Glenn" },
    /* Omaha World Herald, 10 October 1928 */
    { "I go wherever I please, or rather wherever I can land.", "Amelia Earhart, 1928" },
    /* The Spirit of St. Louis, 1953 */
    { "Flying has torn apart the relationship of space and time; it uses our old clock but with new yardsticks.", "Charles Lindbergh, 1953" },
    /* Washington Post Magazine, 11 July 1999 */
    { "Pilots take no special joy in walking. Pilots like flying.", "Neil Armstrong" },
    /* L'Aviation; ses debuts, son developpement, 1908 (translated) */
    { "To invent an airplane is nothing. To build one is something. To fly is everything.", "Ferdinand Ferber, 1908" },
    /* Quoted in Capt. Jepp and the Little Black Book, 2007 */
    { "I didn\xE2\x80\x99t start out to chart the skies; it\xE2\x80\x99s just no one had done it before.", "E. B. Jeppesen" },
    /* Flying the Aeronca, 1981 */
    { "When a flight is proceeding incredibly well, something was forgotten.", "Robert Livingston, 1981" },
    /* Journal, 25 May 1843 */
    { "The Sky is the daily bread of the eyes.", "Ralph Waldo Emerson, 1843" },
    /* Airport Journals, May 2010 */
    { "Flying has taught me more about who I really am than anything I\xE2\x80\x99ve ever done.", "Kurt Russell, 2010" },
    /* Letter to Milton Wright, 9 September 1900 */
    { "Carelessness and overconfidence are usually more dangerous than deliberately accepted risks.", "Wilbur Wright, 1900" },
    /* Financial Times, 17 April 2015 */
    { "We\xE2\x80\x99re an aspiring species that doesn\xE2\x80\x99t have wings.", "Mark Vanhoenacker, 2015" },
    /* Dallas Morning News, 7 December 1933 */
    { "By the time I was 200 feet in the air, I knew I must learn to be a pilot.", "Amelia Earhart, 1933" },
    /* The Flying Man, McClure's Magazine, September 1894 */
    { "No one can realize how substantial the air is, until he feels its supporting power beneath him.", "Otto Lilienthal, 1894" },
    /* Island in the Sky, foreword, 1944 */
    { "Flying is hypnotic and all pilots are willing victims to the spell.", "Ernest K. Gann, 1944" },
    /* Flying the Aeronca, 1981 */
    { "The pilot who teaches himself has a fool for a student.", "Robert Livingston, 1981" },
    /* Popular Mechanics, June 2009 */
    { "Every flying machine has its own unique characteristics, some good, some not so good.", "Neil Armstrong, 2009" },
    /* Nothing by Chance, 1969 */
    { "An airplane stands for freedom, for joy, for the power to understand, and to demonstrate that understanding.", "Richard Bach, 1969" },
    /* 1938; quoted in Women Who Fly, 2018 */
    { "Flying is the only real freedom we are privileged to possess.", "Louise Thaden, 1938" },
    /* Logbook while flying the Atlantic, June 1928 */
    { "I am getting housemaid\xE2\x80\x99s knee kneeling here gulping beauty.", "Amelia Earhart, 1928" },
    /* News conference after his Atlantic flight, May 1927 */
    { "I don\xE2\x80\x99t believe in taking foolish chances. But nothing can be accomplished by not taking a chance at all.", "Charles Lindbergh, 1927" },
    /* The Black Watch, 1989 */
    { "It\xE2\x80\x99s when things are going just right that you\xE2\x80\x99" "d better be suspicious.", "Ernest K. Gann, 1989" },
    /* c. 1896, quoted by Herbert N. Casson, The American Magazine, 1906 */
    { "Every bird is an acrobat.", "Otto Lilienthal" },
    /* Aircraft and Submarines, 1918 */
    { "The successful pilot must have a quick eye and steady nerves.", "Willis J. Abbot, 1918" },
    /* Reaching for the Skies, BBC, 1988 */
    { "A fighter pilot is a man in love with flying.", "Brig. Gen. Robin Olds, 1988" },
    /* The Aeronautical Annual, 1897 */
    { "All agreed that the sensation of coasting on the air was delightful.", "Octave Chanute, 1897" },
    /* Last Flight, 1937 */
    { "The time to worry is three months before a flight.", "Amelia Earhart, 1937" },
    /* Biplane, 1966 */
    { "The man who flies an airplane, then, to be the best possible pilot, must be a believer in the unseen.", "Richard Bach, 1966" },
    /* Gravity's Rainbow, 1973 */
    { "Real flight and dreams of flight go together.", "Thomas Pynchon, 1973" },
    /* c. 1896, quoted by Herbert N. Casson, The American Magazine, 1906 */
    { "We must fly and fall, and fly and fall, until we can fly without falling.", "Otto Lilienthal" },
    /* One Hour to Madness and Joy, Leaves of Grass, 1860 */
    { "O to speed where there is space enough and air enough at last!", "Walt Whitman, 1860" },
    /* American Foundation for the Blind, June 1946 */
    { "It was wonderful to feel the delicate movement of the aircraft through the controls.", "Helen Keller, 1946" },
    /* Journal, 3 April 1852 */
    { "The bluebird carries the sky on his back.", "Henry David Thoreau, 1852" },
    /* My Flight from Hawaii, National Geographic, May 1935 */
    { "Worry and fatigue are relentless enemies to good judgment.", "Amelia Earhart, 1935" },
    /* Letter to Orville Wright, 25 August 1908 */
    { "Do not let yourself be forced into doing anything before you are ready.", "Wilbur Wright, 1908" },
    /* AOPA Pilot, November 1996 */
    { "Mix ignorance with arrogance at low altitude and the results are almost guaranteed to be spectacular.", "Bruce Landsberg, 1996" },
    /* 1921 */
    { "Flying is like the most irresistible intoxication.", "Sydney Carline, 1921" },
    /* The Decline and Fall of the Roman Empire, 1776-1788 */
    { "The winds and the waves are always on the side of the ablest navigators.", "Edward Gibbon" },
    /* Interview, The Disciples of Flight, 2019 */
    { "Life doesn\xE2\x80\x99t get complicated until you land.", "Patty Wagstaff, 2019" },
    /* Of a Fire on the Moon, 1970 */
    { "The love of flying demands the attention of a lover to the moods of weather.", "Norman Mailer, 1970" },
    /* 20 Hrs 40 Mins, 1928 */
    { "Trouble in the air is very rare. It is hitting the ground that causes it.", "Amelia Earhart, 1928" },
    /* High, Wide, and Frightened, foreword, 1938 */
    { "A pilot who says he has never been frightened in an airplane is, I\xE2\x80\x99m afraid, lying.", "Louise Thaden, 1938" },
    /* Locksley Hall, 1842 */
    { "Saw the heavens fill with commerce, argosies of magic sails.", "Alfred, Lord Tennyson, 1842" },
    /* My Secret War, 1979 */
    { "A pilot lives in a world of perfection, or not at all.", "Richard S. Drury, 1979" },
    /* AARP The Magazine, 23 May 2011 */
    { "I\xE2\x80\x99m just another pilot. I love it.", "Harrison Ford, 2011" },
    /* On the Spitfire; Spitfire Ace, 2004 */
    { "You\xE2\x80\x99re not flying an airplane, you\xE2\x80\x99ve got wings on your back.", "Bob Doe, 2004" },
    /* Poenulus (translated) */
    { "Flying without feathers is not easy; my wings have no feathers.", "Plautus, c. 200 BC" },
    /* Fly America First, Hearst's International-Cosmopolitan, October 1929 */
    { "As flying enters into everyday life, the dreams of centuries become actualities.", "Amelia Earhart, 1929" },
    /* English Proverbs, 1670 */
    { "In a calm sea every man is a pilot.", "John Ray, 1670" },
    /* Quoted in The Crowd Pleasers, 2018 */
    { "Always keep an out in your hip pocket.", "Beverly \xE2\x80\x9C" "Bevo\xE2\x80\x9D Howard" },
    /* The Marriage of Heaven and Hell, 1790-1793 */
    { "No bird soars too high, if he soars with his own wings.", "William Blake" },
    /* Code One magazine, April 1995 */
    { "I just wanted to fly airplanes.", "Lt. Col. Jackie Parker, 1995" },
    /* The Telegraph, 7 June 2005 */
    { "All modern aircraft have four dimensions: span, length, height and politics.", "Sir Sydney Camm" },
    /* Tee Emm, RAF training publication, 1943 (origin unknown) */
    { "Any landing you can walk away from is a good one!", "RAF magazine Tee Emm, 1943" },
    /* 20 Hrs 40 Mins, 1928 */
    { "In soloing, as in other activities, it is far easier to start something than it is to finish it.", "Amelia Earhart, 1928" },
    /* My Three Big Flights, 1912 */
    { "Danger is one of the attractions in flying.", "Jean Conneau, 1912" },
    /* Sport Aviation, June 2019 */
    { "If you\xE2\x80\x99re tired of takeoffs, you\xE2\x80\x99re tired of life.", "Dave Matheny, 2019" },
    /* Wind, Sand and Stars, 1939 */
    { "The machine does not isolate man from the great problems of nature but plunges him more deeply into them.", "Antoine de Saint-Exup\xC3\xA9ry, 1939" },
    /* Washington Post Magazine, 11 July 1999 */
    { "Pilots generally take pride in a good landing, not in getting out of the vehicle.", "Neil Armstrong" },
    /* Instagram, 19 August 2020 */
    { "I never tire of the beauty of the earth by day or the sky by night.", "Sully Sullenberger, 2020" },
    /* High Flight, 1941 */
    { "Oh! I have slipped the surly bonds of Earth and danced the skies on laughter-silvered wings.", "John Gillespie Magee Jr., 1941" },
    /* Last Flight, 1937 */
    { "It was a night of stars. Stars hung outside my cockpit window near enough to touch.", "Amelia Earhart, 1937" },
    /* Rolex advertisements, mid-1990s */
    { "If you want to grow old as a pilot, you\xE2\x80\x99ve got to know when to push it, and when to back off.", "Chuck Yeager" },
    /* Flying the Aeronca, 1981 */
    { "A 10 cent fuse will protect itself by destroying the $2,000 radio to which it is attached.", "Robert Livingston, 1981" },
    /* Soaring magazine, 1967 */
    { "Although powered aircraft may express the language of flight, soaring is its eloquence.", "Richard Miller, 1967" },
    /* King James Version */
    { "Yea, he did fly upon the wings of the wind.", "Psalm 18:10" },
    /* The Spirit of St. Louis, 1953 */
    { "Sometimes, flying feels too godlike to be attained by man.", "Charles Lindbergh, 1953" },
    /* On joining Southwest Airlines, 1996 */
    { "All my life, I\xE2\x80\x99ve never been able to get enough airplanes.", "Robert \xE2\x80\x9CHoot\xE2\x80\x9D Gibson, 1996" },
    /* San Diego Union-Tribune, 1992 */
    { "Anybody who\xE2\x80\x99s not interested in model airplanes must have a screw loose someplace.", "Paul MacCready, 1992" },
    /* Fate Is the Hunter, 1961 */
    { "Rule books are paper. They will not cushion a sudden meeting of stone and metal.", "Ernest K. Gann, 1961" },
    /* 20 Hrs 40 Mins, 1928 */
    { "Ours is the commencement of a flying age, and I am happy to have popped into existence at a period so interesting.", "Amelia Earhart, 1928" },
};

/* Shown on their own date instead, and only then. */
static const struct {
    int mon, mday;
    quote_t q;
} DATED[] = {
    /* New Year's Day. Gold medal acceptance speech, Paris, 5 November 1908 */
    { 1, 1, { "We can see far enough already to be certain that the future will be glorious.", "Wilbur Wright, 1908" } },
    /* Wilbur Wright born, 1867. Letter to Octave Chanute, 13 May 1900 */
    { 4, 16, { "It is possible to fly without motors, but not without knowledge and skill.", "Wilbur Wright, 1900" } },
    /* Lindbergh lands in Paris, 1927. The Spirit of St. Louis, 1953, on sighting Ireland in 1927 */
    { 5, 21, { "I\xE2\x80\x99ve been to eternity and back.", "Charles Lindbergh, 1953" } },
    /* First nonstop Atlantic flight, 1919. On hearing of Alcock and Brown's flight; quoted in Famous First Flights That Changed History, 1968 */
    { 6, 15, { "What? Only sixteen hours! Are you sure?", "Orville Wright, 1919" } },
    /* Apollo 11 lands, 1969. Apollo 11, 20 July 1969 */
    { 7, 20, { "That\xE2\x80\x99s one small step for [a] man; one giant leap for mankind.", "Neil Armstrong, 1969" } },
    /* Amelia Earhart born, 1897. The Fun of It, 1932 */
    { 7, 24, { "Flying might not be all plain sailing, but the fun of it is worth the price.", "Amelia Earhart, 1932" } },
    /* Bleriot crosses the Channel, 1909. Quoted in Les chevaliers de l'air, 1923 (translated) */
    { 7, 25, { "The most beautiful dream that has haunted the heart of man since Icarus is today reality.", "Louis Bl\xC3\xA9riot" } },
    /* Orville Wright born, 1871. The Future of the Aeroplane, Country Life in America, January 1909 */
    { 8, 19, { "The exhilaration of flying is too keen, the pleasure too great, for it to be neglected as a sport.", "Orville Wright, 1909" } },
    /* Yeager breaks the sound barrier, 1947. Air Force magazine, September 1985 */
    { 10, 14, { "There\xE2\x80\x99s no such thing as a natural-born pilot.", "Chuck Yeager, 1985" } },
    /* First powered flight, 1903. Telegram to Milton Wright, 17 December 1903 */
    { 12, 17, { "Success four flights Thursday morning all against twenty one mile wind.", "Orville Wright, telegram, 1903" } },
    /* Christmas Day. Broadcast from lunar orbit, 24 December 1968 */
    { 12, 25, { "Good night, good luck, a Merry Christmas, and God bless all of you, all of you on the good Earth.", "Frank Borman, Apollo 8, 1968" } },
};

#define N       ((int)(sizeof QUOTES / sizeof QUOTES[0]))
#define N_DATED ((int)(sizeof DATED / sizeof DATED[0]))

int quotes_count(void) { return N + N_DATED; }

const quote_t *quote_get(int index) { return index < N ? &QUOTES[index] : &DATED[index - N].q; }

const quote_t *quote_for(time_t now)
{
    struct tm tm;
    localtime_r(&now, &tm);
    for (int i = 0; i < N_DATED; i++)
        if (DATED[i].mon == tm.tm_mon + 1 && DATED[i].mday == tm.tm_mday) return &DATED[i].q;
    int y = tm.tm_year + 1900, day = tm.tm_yday;
    int leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
    if (!leap && day >= 59) day++; /* skip February 29 */
    return &QUOTES[day % N];
}
