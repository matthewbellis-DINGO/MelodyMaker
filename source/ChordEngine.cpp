#include "ChordEngine.h"

namespace Chords
{
    namespace
    {
        int pitchClass (int pitch)
        {
            return ((pitch % 12) + 12) % 12;
        }

        double average (const std::vector<int>& notes)
        {
            double sum = 0.0;
            for (int n : notes)
                sum += n;
            return notes.empty() ? 60.0 : sum / (double) notes.size();
        }

        // Symbols, spelled as UTF-8 bytes so the source stays plain ASCII
        juce::String flatSign() { return juce::String::fromUTF8 ("\xe2\x99\xad"); }
        juce::String enDash() { return juce::String::fromUTF8 ("\xe2\x80\x93"); }
        juce::String middleDot() { return juce::String::fromUTF8 ("\xc2\xb7"); }
        juce::String ellipsis() { return juce::String::fromUTF8 ("\xe2\x80\xa6"); }
        juce::String degreeSign() { return juce::String::fromUTF8 ("\xc2\xb0"); }

        int parentIndex (int scale)
        {
            // Pentatonics and blues borrow their parent scale's chords
            switch (scale)
            {
                case 2: return 1;  // major pentatonic -> major
                case 6: return 5;  // minor pentatonic -> natural minor
                case 10: return 5; // blues -> natural minor
                case 0: return 1;
                default: return juce::jlimit (1, Engine::numScaleChoices - 1, scale);
            }
        }

        // Semitones above the key for a scale degree (0-based, can go past the octave)
        int degreeOffset (const std::vector<int>& scale, int degree)
        {
            return scale[(size_t) (degree % 7)] + 12 * (degree / 7);
        }

        bool inScale (const std::vector<int>& scale, int semitonesAboveKey)
        {
            return std::find (scale.begin(), scale.end(), pitchClass (semitonesAboveKey)) != scale.end();
        }

        std::vector<int> triad (Quality q)
        {
            switch (q)
            {
                case Quality::minor: return { 0, 3, 7 };
                case Quality::diminished: return { 0, 3, 6 };
                case Quality::augmented: return { 0, 4, 8 };
                case Quality::sus2: return { 0, 2, 7 };
                case Quality::sus4: return { 0, 5, 7 };
                case Quality::major: break;
            }
            return { 0, 4, 7 };
        }

        Quality diatonicQuality (const std::vector<int>& scale, int degree)
        {
            const int d = degree - 1;
            const int root = degreeOffset (scale, d);
            const int third = degreeOffset (scale, d + 2) - root;
            const int fifth = degreeOffset (scale, d + 4) - root;

            if (third == 4 && fifth == 7)
                return Quality::major;
            if (third == 3 && fifth == 7)
                return Quality::minor;
            if (third == 3 && fifth == 6)
                return Quality::diminished;
            return Quality::augmented;
        }

        //==============================================================================
        // The progression library: real progressions from the plan's Chord research tab
        // (Hooktheory, de Clercq and Temperley, dance music guides), plus each mode's
        // signature ones. Numerals are relative to the key: upper case = major,
        // lower case = minor, b = flat. "7" and "maj7" ask for that 7th.
        struct Entry
        {
            const char* name;
            const char* chords;
            const char* feel;
            bool minorKey;
            std::array<float, 3> moods;  // how likely for Euphoric, Dark, Dreamy
            std::array<float, 4> styles; // how likely for Pop, House, Deep house, Trance
            bool sameShape = false;      // chord memory: every chord the first one's shape
        };

        const std::vector<Entry>& entries()
        {
            static const std::vector<Entry> list {
                // Major keys, four chords
                { "Four chords", "I V vi IV", "Uplifting, familiar", false, { 3, 1, 1 }, { 3, 3, 1, 2 } },
                { "Four chords, from IV", "IV I V vi", "Hopeful, lifting", false, { 3, 1, 1 }, { 2, 3, 1, 2 } },
                { "Minor start", "vi IV I V", "Wistful, emotional", false, { 1, 3, 2 }, { 3, 1, 1, 3 } },
                { "Minor start, home ending", "vi IV V I", "Wistful, then home", false, { 1, 3, 1 }, { 1, 3, 1, 3 } },
                { "50s", "I vi IV V", "Nostalgic", false, { 2, 1, 2 }, { 3, 1, 1, 1 } },
                { "Royal road", "IVmaj7 V7 iii7 vi", "Bittersweet, lush", false, { 1, 2, 3 }, { 2, 1, 3, 1 } },
                { "Mixolydian rock", "I bVII IV I", "Swagger", false, { 3, 1, 1 }, { 2, 2, 1, 1 } },
                { "Mixolydian rock", "I bVII IV IV", "Swagger", false, { 2, 1, 1 }, { 1, 2, 1, 1 } },
                { "Mixolydian rock", "IV bVII I I", "Swagger", false, { 2, 1, 2 }, { 1, 2, 1, 1 } },
                { "Mario cadence", "bVI bVII I I", "Triumphant", false, { 3, 0, 1 }, { 2, 2, 0, 3 } },
                { "Minor iv", "I IV iv I", "Sad, tender", false, { 0, 3, 2 }, { 3, 1, 2, 1 } },
                { "ii\xe2\x80\x93V\xe2\x80\x93I", "ii7 V7 Imaj7 Imaj7", "Smooth, jazzy", false, { 1, 1, 3 }, { 1, 2, 3, 0 } },
                { "Creep", "I III IV iv", "Yearning", false, { 0, 3, 2 }, { 2, 0, 1, 1 } },
                { "Three chords", "I IV V IV", "Broad, bright", false, { 3, 0, 1 }, { 3, 3, 0, 2 } },
                { "Progressive house", "I VI IV V", "Big, lifting", false, { 3, 1, 1 }, { 1, 3, 1, 3 } },
                { "Circle turnaround", "III vi ii V", "Moody, rolling", false, { 1, 2, 3 }, { 1, 2, 3, 0 } },
                { "Lydian float", "I II vi V", "Floating, bright", false, { 2, 0, 3 }, { 1, 1, 2, 1 } },
                { "Lydian float", "I II iii II", "Floating, bright", false, { 1, 0, 3 }, { 1, 1, 2, 1 } },

                // Major keys, two chords and one
                { "Two-chord rock", "I IV", "Easy, bouncy", false, { 2, 0, 2 }, { 2, 3, 2, 1 } },
                { "Two-chord rock", "vi IV", "Bittersweet, rolling", false, { 1, 3, 2 }, { 2, 2, 2, 2 } },
                { "Two-chord rock", "I bVII", "Swagger", false, { 2, 1, 1 }, { 1, 3, 1, 1 } },
                { "Two-chord rock", "I ii", "Smooth, laid back", false, { 1, 0, 3 }, { 1, 1, 3, 0 } },
                { "Two-chord rock", "I V", "Bright, open", false, { 2, 0, 1 }, { 2, 2, 1, 2 } },
                { "Lydian float", "I II", "Floating, bright", false, { 2, 0, 3 }, { 1, 1, 2, 1 } },
                { "One-chord vamp", "I", "Hypnotic", false, { 1, 1, 1 }, { 1, 1, 1, 1 } },

                // Minor keys, four chords
                { "Epic minor", "i bVI bIII bVII", "Emotional, powerful", true, { 2, 3, 1 }, { 2, 2, 1, 3 } },
                { "Aeolian shuttle", "i bVII bVI bVII", "Driving, loops forever", true, { 1, 3, 1 }, { 1, 2, 1, 3 } },
                { "Andalusian cadence", "i bVII bVI V", "Dramatic, Spanish", true, { 0, 3, 1 }, { 2, 1, 1, 2 } },
                { "Minor rise", "i bVI bVII i", "Rising, resolved", true, { 2, 2, 1 }, { 1, 2, 1, 3 } },
                { "Mario cadence, minor", "bVI bVII i i", "Heroic", true, { 3, 1, 0 }, { 1, 2, 0, 3 } },
                { "Minor cadence", "i iv V i", "Dark, resolved", true, { 0, 3, 1 }, { 2, 1, 1, 2 } },
                { "Minor cadence", "i bVI iv V", "Dark, pulling", true, { 0, 3, 1 }, { 2, 1, 1, 2 } },
                { "Minor cadence", "bVI iv V i", "Dark, resolved", true, { 0, 3, 1 }, { 1, 1, 1, 2 } },
                { "Chord memory", "i iv v bvii", "Deep, hypnotic", true, { 0, 1, 2 }, { 0, 1, 3, 0 }, true },
                { "Dorian groove", "i bVII IV i", "Funky, hopeful", true, { 1, 1, 3 }, { 1, 3, 3, 1 } },
                { "Dorian groove", "i IV bIII bVII", "Funky, hopeful", true, { 1, 1, 3 }, { 1, 2, 3, 1 } },
                { "Phrygian edge", "i bII bvii i", "Tense, exotic", true, { 0, 3, 1 }, { 1, 1, 1, 2 } },
                { "Phrygian edge", "i bVI bII i", "Tense, exotic", true, { 0, 3, 1 }, { 1, 1, 1, 2 } },

                // Minor keys, two chords and one
                { "Minor vamp", "i iv", "Deep, smoky", true, { 0, 2, 3 }, { 1, 2, 3, 1 } },
                { "Minor rock", "i bVII", "Driving", true, { 1, 2, 1 }, { 1, 2, 2, 2 } },
                { "Minor sway", "i bVI", "Brooding", true, { 1, 3, 2 }, { 1, 1, 2, 3 } },
                { "Dorian groove", "i IV", "Funky, hopeful", true, { 1, 1, 3 }, { 1, 3, 3, 1 } },
                { "Phrygian edge", "i bII", "Tense, exotic", true, { 0, 3, 1 }, { 1, 1, 1, 2 } },
                { "Chord memory", "i iv", "Deep, hypnotic", true, { 0, 1, 2 }, { 0, 1, 3, 0 }, true },
                { "One-chord vamp", "i", "Hypnotic", true, { 1, 1, 1 }, { 1, 1, 1, 1 } },
            };
            return list;
        }

        // One chord of a pattern: where its root sits above the key, and its type
        struct Slot
        {
            int offset = 0; // semitones above the key, 0 to 11
            Quality quality = Quality::major;
            Seventh seventh = Seventh::none; // asked for by the pattern ("V7", "IVmaj7")

            bool operator== (const Slot& other) const { return offset == other.offset && quality == other.quality; }
        };

        std::vector<Slot> parse (const juce::String& numerals)
        {
            static const char* romans[] = { "VII", "III", "VI", "IV", "II", "V", "I" };
            static const int degrees[] = { 7, 3, 6, 4, 2, 5, 1 };
            static const int majorScale[] = { 0, 2, 4, 5, 7, 9, 11 };

            std::vector<Slot> slots;
            for (auto token : juce::StringArray::fromTokens (numerals, " ", {}))
            {
                if (token.isEmpty())
                    continue;

                int accidental = 0;
                if (token.startsWithChar ('b'))
                    accidental = -1;
                else if (token.startsWithChar ('#'))
                    accidental = 1;
                if (accidental != 0)
                    token = token.substring (1);

                int degree = 1, romanLength = 1;
                for (int i = 0; i < 7; ++i)
                    if (token.startsWithIgnoreCase (romans[i]))
                    {
                        degree = degrees[i];
                        romanLength = (int) strlen (romans[i]);
                        break;
                    }

                Slot slot;
                slot.offset = pitchClass (majorScale[degree - 1] + accidental);
                slot.quality = juce::CharacterFunctions::isUpperCase (token[0]) ? Quality::major : Quality::minor;

                const auto rest = token.substring (romanLength);
                if (rest.startsWith ("dim"))
                    slot.quality = Quality::diminished;
                if (rest.contains ("maj7"))
                    slot.seventh = Seventh::major7;
                else if (rest.contains ("7"))
                    slot.seventh = Seventh::minor7;

                slots.push_back (slot);
            }
            return slots;
        }

        bool slotInScale (const std::vector<int>& scale, const Slot& slot)
        {
            for (int tone : triad (slot.quality))
                if (! inScale (scale, slot.offset + tone))
                    return false;
            return true;
        }

        // The plain major and natural minor scales borrow; the modes keep their own colour
        bool isPlainParent (int parent) { return parent == 1 || parent == 5; }

        // Borrowed chords songs commonly use (de Clercq and Temperley): bVII, bVI, iv, bIII
        // in a major key, plus III and VI (Creep, progressive house). In a minor key, a major V.
        bool borrowAllowed (bool minorKey, const Slot& slot)
        {
            using Q = Quality;
            if (minorKey)
                return slot == Slot { 7, Q::major };

            static const Slot allowed[] = { { 10, Q::major }, { 8, Q::major }, { 5, Q::minor }, { 3, Q::major }, { 4, Q::major }, { 9, Q::major } };
            for (const auto& a : allowed)
                if (slot == a)
                    return true;
            return false;
        }

        bool slotFits (const std::vector<int>& scale, int parent, bool minorKey, const Slot& slot)
        {
            return slotInScale (scale, slot) || (isPlainParent (parent) && borrowAllowed (minorKey, slot));
        }

        bool entryFits (const Entry& entry, const std::vector<Slot>& slots, int parent, bool minorKey)
        {
            if (entry.minorKey != minorKey)
                return false;
            if (entry.sameShape)
                return parent == 5; // chromatic by design, so only over the plain minor scale

            const auto& scale = Engine::scaleIntervals (parent);
            for (const auto& slot : slots)
                if (! slotFits (scale, parent, minorKey, slot))
                    return false;
            return true;
        }

        // Roughly how often songs make a move, from the research: out of I, most often to IV,
        // then V, then bVII. Into I, most often from IV, then V. Roots most often move by a
        // 4th. After iii comes vi or IV 93% of the time.
        float moveWeight (const Slot& from, const Slot& to)
        {
            if (from == to)
                return 0.3f;

            float weight = 1.0f;
            const int motion = pitchClass (to.offset - from.offset);
            if (motion == 5 || motion == 7)
                weight *= 1.6f;
            if (from.offset == 0)
                weight *= to.offset == 5 ? 1.8f : to.offset == 7 ? 1.5f : to.offset == 10 ? 1.3f : 1.0f;
            if (to.offset == 0)
                weight *= from.offset == 5 ? 1.8f : from.offset == 7 ? 1.5f : from.offset == 10 ? 1.2f : 1.0f;
            if (from.offset == 4 && from.quality == Quality::minor)
                weight *= (to.offset == 9 || to.offset == 5) ? 2.5f : 0.3f;
            return weight;
        }

        // Safe swaps: chords that do the same job. Major: I and vi, IV and ii, V and bVII.
        // Minor, the same jobs: i and bIII, iv and bVI, bVII and v.
        std::vector<Slot> safeSwaps (bool minorKey, const Slot& slot)
        {
            using Q = Quality;
            using Pairs = std::array<std::pair<Slot, Slot>, 3>;
            static const Pairs majorPairs { { { { 0, Q::major }, { 9, Q::minor } }, { { 5, Q::major }, { 2, Q::minor } }, { { 7, Q::major }, { 10, Q::major } } } };
            static const Pairs minorPairs { { { { 0, Q::minor }, { 3, Q::major } }, { { 5, Q::minor }, { 8, Q::major } }, { { 10, Q::major }, { 7, Q::minor } } } };

            std::vector<Slot> result;
            for (const auto& [a, b] : minorKey ? minorPairs : majorPairs)
            {
                if (slot == a)
                    result.push_back (b);
                else if (slot == b)
                    result.push_back (a);
            }
            return result;
        }

        template <typename Option>
        const Option* pickWeighted (const std::vector<Option>& options, juce::Random& rng)
        {
            float total = 0.0f;
            for (const auto& option : options)
                total += option.weight;
            if (options.empty() || total <= 0.0f)
                return options.empty() ? nullptr : &options[(size_t) rng.nextInt ((int) options.size())];

            float r = rng.nextFloat() * total;
            for (const auto& option : options)
            {
                r -= option.weight;
                if (r <= 0.0f)
                    return &option;
            }
            return &options.back();
        }

        juce::String slotNumeral (const Slot& slot)
        {
            Chord chord;
            chord.root = slot.offset;
            chord.quality = slot.quality;
            return numeral (chord, 0);
        }

        // Swaps one chord (between positions from and to) for one that does the same job,
        // weighted by how natural its moves in and out are. Never the first chord, which
        // gives the progression its identity, and never into a repeat of a neighbour.
        // Returns what changed, e.g. "V swapped for bVII", or nothing.
        juce::String swapOne (std::vector<Slot>& loop, int from, int to, bool minorKey, int parent, juce::Random& rng)
        {
            struct Option
            {
                int index;
                Slot slot;
                float weight;
            };

            const auto& scale = Engine::scaleIntervals (parent);
            const int n = (int) loop.size();
            std::vector<Option> options;

            for (int i = juce::jmax (1, from); i < juce::jmin (to, n); ++i)
                for (const auto& candidate : safeSwaps (minorKey, loop[(size_t) i]))
                {
                    const auto& previous = loop[(size_t) ((i + n - 1) % n)];
                    const auto& next = loop[(size_t) ((i + 1) % n)];
                    if (! slotFits (scale, parent, minorKey, candidate) || candidate == previous || candidate == next)
                        continue;
                    options.push_back ({ i, candidate, moveWeight (previous, candidate) * moveWeight (candidate, next) });
                }

            const auto* choice = pickWeighted (options, rng);
            if (choice == nullptr)
                return {};

            const auto old = loop[(size_t) choice->index];
            loop[(size_t) choice->index] = choice->slot;
            return slotNumeral (old) + " swapped for " + slotNumeral (choice->slot);
        }

        // Dark leans on minor chords even in a major key: borrow iv for IV, or bVI for V
        juce::String darken (std::vector<Slot>& loop)
        {
            using Q = Quality;
            for (const auto& [from, to] : { std::pair<Slot, Slot> { { 5, Q::major }, { 5, Q::minor } }, std::pair<Slot, Slot> { { 7, Q::major }, { 8, Q::major } } })
                for (int i = (int) loop.size() - 1; i >= 1; --i)
                    if (loop[(size_t) i] == from)
                    {
                        loop[(size_t) i] = to;
                        return slotNumeral (from) + " swapped for " + slotNumeral (to);
                    }
            return {};
        }

        // The endings songs use most, leading back to the home chord: IV-V-I, V-IV-I,
        // bVII-IV-I (and in minor: bVI-bVII-i, iv-V-i, bVII-iv-i)
        juce::String addEnding (std::vector<Slot>& loop, bool minorKey, int parent, juce::Random& rng)
        {
            using Q = Quality;
            struct Option
            {
                Slot a, b;
                float weight;
            };

            const std::vector<Option> all = minorKey
                ? std::vector<Option> { { { 8, Q::major }, { 10, Q::major }, 3.0f }, { { 5, Q::minor }, { 7, Q::major }, 2.0f }, { { 10, Q::major }, { 5, Q::minor }, 1.0f } }
                : std::vector<Option> { { { 5, Q::major }, { 7, Q::major }, 3.0f }, { { 7, Q::major }, { 5, Q::major }, 2.0f }, { { 10, Q::major }, { 5, Q::major }, 1.5f } };

            const auto& scale = Engine::scaleIntervals (parent);
            const size_t n = loop.size();
            std::vector<Option> options;
            for (const auto& option : all)
                if (slotFits (scale, parent, minorKey, option.a) && slotFits (scale, parent, minorKey, option.b)
                    && ! (loop[n - 2] == option.a && loop[n - 1] == option.b) && ! (loop[n - 3] == option.a))
                    options.push_back (option);

            const auto* choice = pickWeighted (options, rng);
            if (choice == nullptr)
                return {};

            loop[n - 2] = choice->a;
            loop[n - 1] = choice->b;
            return "second time round ends " + slotNumeral (choice->a) + enDash() + slotNumeral (choice->b);
        }

        // Last resort for second time round, in modes with few swaps: change a chord near
        // the end to one that leads home (V, IV, bVII...) and fits the scale
        juce::String changeNearEnd (std::vector<Slot>& loop, bool minorKey, int parent)
        {
            using Q = Quality;
            const std::vector<Slot> leadsHome = minorKey
                ? std::vector<Slot> { { 7, Q::major }, { 10, Q::major }, { 5, Q::minor }, { 7, Q::minor }, { 8, Q::major } }
                : std::vector<Slot> { { 7, Q::major }, { 5, Q::major }, { 10, Q::major }, { 2, Q::minor }, { 9, Q::minor } };

            const auto& scale = Engine::scaleIntervals (parent);
            const int n = (int) loop.size();
            for (int i = n - 1; i >= n - 3; --i)
                for (const auto& candidate : leadsHome)
                {
                    const auto& previous = loop[(size_t) (i - 1)];
                    const auto& next = loop[(size_t) ((i + 1) % n)];
                    if (candidate == loop[(size_t) i] || candidate == previous || candidate == next || ! slotFits (scale, parent, minorKey, candidate))
                        continue;

                    const auto old = loop[(size_t) i];
                    loop[(size_t) i] = candidate;
                    return slotNumeral (old) + " changed to " + slotNumeral (candidate);
                }
            return {};
        }

        //==============================================================================
        // How the chords sound: chances of a 7th, a 9th on top of a 7th, an add9, and a sus,
        // set by Style, then Mood, then Soul colour
        struct Colour
        {
            float seventh = 0.0f, ninth = 0.0f, add9 = 0.0f, sus = 0.0f;
            bool spread = false;
        };

        Colour colourFor (const Engine::Settings& settings)
        {
            Colour c;
            switch (juce::jlimit (0, 3, settings.style))
            {
                case 0: c = { 0.0f, 0.0f, 0.15f, 0.15f, false }; break; // Pop: triads, the odd add9 or sus
                case 1: c = { 0.0f, 0.0f, 0.4f, 0.1f, false }; break;   // House: bright triads and add9s
                case 2: c = { 1.0f, 0.6f, 0.0f, 0.0f, false }; break;   // Deep house: m7, m9, maj7
                default: c = { 0.0f, 0.0f, 0.1f, 0.35f, true }; break;  // Trance: big triads and sus, spread wide
            }

            switch (juce::jlimit (0, 2, settings.mood))
            {
                case 0: // Euphoric: brighter
                    c.add9 += 0.15f;
                    c.sus += 0.05f;
                    break;
                case 1: // Dark: plainer, the odd 7th
                    if (settings.style != 2)
                        c.seventh = 0.25f;
                    c.ninth *= 0.6f;
                    c.add9 *= 0.5f;
                    c.sus *= 0.5f;
                    break;
                default: // Dreamy: 7ths, often 9ths
                    c.seventh = 1.0f;
                    c.ninth = juce::jmax (c.ninth, 0.5f);
                    c.sus *= 0.5f;
                    break;
            }

            if (settings.soul) // the R&B trick: major 7ths and minor 7ths with 9ths
            {
                c.seventh = 1.0f;
                c.ninth = 1.0f;
                c.add9 = 0.0f;
                c.sus = 0.0f;
            }
            return c;
        }

        // Adds colour notes, only ever from the scale, so borrowed chords stay clean
        void colourChord (Chord& chord, const Slot& slot, const Colour& colour, const std::vector<int>& scale, bool isFirst, juce::Random& rng)
        {
            const auto has = [&] (int semitonesAboveRoot) { return inScale (scale, slot.offset + semitonesAboveRoot); };
            const float susRoll = rng.nextFloat(), seventhRoll = rng.nextFloat(), ninthRoll = rng.nextFloat();

            // A 7th the pattern asks for ("V7", "IVmaj7")
            if (slot.seventh == Seventh::major7 && has (11))
                chord.seventh = Seventh::major7;
            else if (slot.seventh == Seventh::minor7 && has (10))
                chord.seventh = Seventh::minor7;

            // Sus chords hang, so never on the home chord, which is where things land
            if (chord.quality == Quality::major && chord.seventh == Seventh::none && ! isFirst && slot.offset != 0 && susRoll < colour.sus)
            {
                if (has (5))
                    chord.quality = Quality::sus4;
                else if (has (2))
                    chord.quality = Quality::sus2;
                if (chord.quality != Quality::major)
                    return;
            }

            if (chord.seventh == Seventh::none && seventhRoll < colour.seventh)
            {
                if (chord.quality == Quality::major)
                    chord.seventh = has (11) ? Seventh::major7 : has (10) ? Seventh::minor7 : Seventh::none;
                else if (chord.quality == Quality::minor && has (10))
                    chord.seventh = Seventh::minor7;
            }

            const float ninthChance = chord.seventh != Seventh::none ? colour.ninth : colour.add9;
            if (ninthRoll < ninthChance && has (2))
                chord.upper = Upper::ninth;
        }
    }

    //==============================================================================
    bool Chord::sameHarmony (const Chord& other) const
    {
        return root == other.root && quality == other.quality && seventh == other.seventh && upper == other.upper;
    }

    std::vector<int> intervals (const Chord& c)
    {
        auto result = triad (c.quality);

        if (c.seventh == Seventh::minor7)
            result.push_back (10);
        else if (c.seventh == Seventh::major7)
            result.push_back (11);

        if (c.upper != Upper::none)
            result.push_back (14);
        if (c.upper == Upper::eleventh)
            result.push_back (17);
        if (c.upper == Upper::thirteenth)
            result.push_back (21);

        std::sort (result.begin(), result.end());
        result.erase (std::unique (result.begin(), result.end()), result.end());
        return result;
    }

    juce::String name (const Chord& c)
    {
        static const char* noteNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const juce::String root = noteNames[pitchClass (c.root)];
        const juce::String number = c.upper == Upper::ninth ? "9" : c.upper == Upper::eleventh ? "11" : c.upper == Upper::thirteenth ? "13" : "7";
        const juce::String sus = c.quality == Quality::sus2 ? "sus2" : "sus4";

        if (c.seventh == Seventh::none)
        {
            juce::String base;
            switch (c.quality)
            {
                case Quality::minor: base = "m"; break;
                case Quality::diminished: base = "dim"; break;
                case Quality::augmented: base = "aug"; break;
                case Quality::sus2:
                case Quality::sus4: base = sus; break;
                case Quality::major: break;
            }
            return c.upper == Upper::none ? root + base : root + base + "add" + number;
        }

        if (c.seventh == Seventh::major7)
        {
            switch (c.quality)
            {
                case Quality::minor: return root + "m(maj" + number + ")";
                case Quality::diminished: return root + "dim(maj7)";
                case Quality::augmented: return root + "aug(maj7)";
                case Quality::sus2:
                case Quality::sus4: return root + "maj" + number + sus;
                case Quality::major: break;
            }
            return root + "maj" + number;
        }

        switch (c.quality)
        {
            case Quality::minor: return root + "m" + number;
            case Quality::diminished: return root + "m7b5";
            case Quality::augmented: return root + "aug7";
            case Quality::sus2:
            case Quality::sus4: return root + number + sus;
            case Quality::major: break;
        }
        return root + number;
    }

    const std::vector<int>& parentScale (int scale)
    {
        return Engine::scaleIntervals (parentIndex (scale));
    }

    juce::String numeral (const Chord& chord, int key)
    {
        static const char* romans[] = { "I", "II", "II", "III", "III", "IV", "V", "V", "VI", "VI", "VII", "VII" };
        static const bool flats[] = { false, true, false, true, false, false, true, false, true, false, true, false };

        const int offset = pitchClass (chord.root - key);
        juce::String roman (romans[offset]);
        if (chord.quality == Quality::minor || chord.quality == Quality::diminished)
            roman = roman.toLowerCase();

        juce::String text = (flats[offset] ? flatSign() : juce::String()) + roman;
        switch (chord.quality)
        {
            case Quality::diminished: text << degreeSign(); break;
            case Quality::augmented: text << "+"; break;
            case Quality::sus2:
            case Quality::sus4: text << "sus"; break;
            case Quality::major:
            case Quality::minor: break;
        }
        return text;
    }

    int loopLength (const Progression& progression)
    {
        const auto& chords = progression.chords;
        const int n = (int) chords.size();
        for (int period = 1; period < n; ++period)
        {
            if (n % period != 0)
                continue;

            bool repeats = true;
            for (int i = period; i < n && repeats; ++i)
                repeats = chords[(size_t) i].sameHarmony (chords[(size_t) (i % period)]);
            if (repeats)
                return period;
        }
        return n;
    }

    juce::String numerals (const Progression& progression)
    {
        const int period = loopLength (progression);
        const int shown = juce::jmin (period, 8);

        juce::StringArray parts;
        for (int i = 0; i < shown; ++i)
            parts.add (numeral (progression.chords[(size_t) i], progression.settings.key));

        auto text = parts.joinIntoString (enDash());
        if (period > shown)
            text << enDash() << ellipsis();
        return text;
    }

    juce::String describe (const Progression& progression)
    {
        if (progression.isEmpty())
            return {};

        auto text = numerals (progression);
        if (! progression.edited && progression.patternName.isNotEmpty())
        {
            text << " " << middleDot() << " " << progression.patternName;
            if (progression.variation.isNotEmpty())
                text << ", " << progression.variation;
        }
        return text;
    }

    bool isBorrowed (const Chord& chord, int key, int scale)
    {
        const auto& parent = parentScale (scale);
        for (int tone : triad (chord.quality))
            if (! inScale (parent, chord.root - key + tone))
                return true;
        return false;
    }

    std::vector<int> inversionOrder (const Chord& chord)
    {
        auto tones = intervals (chord);
        std::sort (tones.begin(), tones.end(), [] (int a, int b) { return a % 12 < b % 12; });
        return tones;
    }

    std::vector<int> voice (const Chord& chord, const std::vector<int>& previous)
    {
        // Stack the notes in pitch order within an octave (a 9th sits next to the root),
        // so every voicing stays compact
        const auto tones = inversionOrder (chord);
        const int count = (int) tones.size();
        const int fixedInversion = chord.inversion >= 0 ? chord.inversion % count : -1;
        std::vector<int> best;
        double bestCost = 1.0e9;

        // Try every inversion (which chord note is lowest), with the lowest note anywhere
        // from G2 to E4, stacking the rest close above it
        for (int inversion = 0; inversion < count; ++inversion)
        {
            if (fixedInversion >= 0 && inversion != fixedInversion)
                continue;

            for (int lowest = 43; lowest <= 64; ++lowest)
            {
                if (pitchClass (lowest - chord.root - tones[(size_t) inversion]) != 0)
                    continue;

                std::vector<int> notes { lowest };
                for (int j = 1; j < count; ++j)
                {
                    const int target = pitchClass (chord.root + tones[(size_t) ((inversion + j) % count)]);
                    int next = notes.back() + 1;
                    while (pitchClass (next) != target)
                        ++next;
                    notes.push_back (next);
                }

                if (notes.back() > 79)
                    continue;

                // Keep chords within about an octave
                double cost = 0.5 * juce::jmax (0, notes.back() - notes.front() - 12);
                if (previous.empty())
                {
                    // First chord: root position, centred just below middle C
                    cost += std::abs (average (notes) - 58.0) + (inversion == 0 || fixedInversion >= 0 ? 0.0 : 4.0);
                }
                else
                {
                    // Every note moves as little as possible, and the chords don't drift off
                    for (int note : notes)
                    {
                        int nearest = 127;
                        for (int p : previous)
                            nearest = juce::jmin (nearest, std::abs (note - p));
                        cost += nearest;
                    }
                    cost += 0.5 * std::abs (average (notes) - average (previous));
                    cost += 0.25 * std::abs (average (notes) - 58.0);
                }

                if (cost < bestCost)
                {
                    bestCost = cost;
                    best = notes;
                }
            }
        }

        return best;
    }

    void relayout (Progression& progression)
    {
        int start = 0;
        for (auto& chord : progression.chords)
        {
            chord.length = juce::jmax (1, chord.length);
            chord.start = start;
            start += chord.length;
        }
    }

    void revoice (Progression& progression)
    {
        std::vector<int> previous; // where the last chord sat before its octave and spread
        const Chord* previousChord = nullptr;
        const auto shape = progression.sameShape && ! progression.chords.empty() ? intervals (progression.chords.front()) : std::vector<int> {};

        for (auto& chord : progression.chords)
        {
            std::vector<int> base;

            // Chord memory: the same shape as the chord before, every note moved the same
            // distance, whichever way keeps it nearest the middle
            if (! shape.empty() && previousChord != nullptr && chord.inversion < 0
                && intervals (chord) == shape && intervals (*previousChord) == shape)
            {
                const int up = pitchClass (chord.root - previousChord->root);
                double bestCost = 1.0e9;
                for (int distance : { up, up - 12 })
                {
                    auto moved = previous;
                    for (auto& pitch : moved)
                        pitch += distance;
                    if (moved.front() < 43 || moved.back() > 79)
                        continue;

                    const double cost = std::abs (distance) + std::abs (average (moved) - 58.0);
                    if (cost < bestCost)
                    {
                        bestCost = cost;
                        base = moved;
                    }
                }
            }

            if (base.empty())
                base = voice (chord, previous);

            previous = base;
            previousChord = &chord;

            if (chord.spread && base.size() >= 3)
            {
                base[1] += 12;
                std::sort (base.begin(), base.end());
                if (base.back() > 84) // too high once opened out: bring it down an octave
                    for (auto& pitch : base)
                        pitch -= 12;
            }

            const int shift = 12 * juce::jlimit (-2, 2, chord.octave);
            for (auto& pitch : base)
                pitch = juce::jlimit (0, 127, pitch + shift);

            chord.voicing = base;
        }
    }

    std::vector<DiatonicOption> diatonicChords (int key, int scale)
    {
        static const char* upper[] = { "I", "II", "III", "IV", "V", "VI", "VII" };
        static const char* lower[] = { "i", "ii", "iii", "iv", "v", "vi", "vii" };
        const auto& parent = Engine::scaleIntervals (parentIndex (scale));

        std::vector<DiatonicOption> options;
        for (int degree = 1; degree <= 7; ++degree)
        {
            DiatonicOption option;
            option.root = pitchClass (key + degreeOffset (parent, degree - 1));
            option.quality = diatonicQuality (parent, degree);

            switch (option.quality)
            {
                case Quality::major: option.numeral = upper[degree - 1]; break;
                case Quality::minor: option.numeral = lower[degree - 1]; break;
                case Quality::diminished: option.numeral = juce::String (lower[degree - 1]) + degreeSign(); break;
                case Quality::augmented: option.numeral = juce::String (upper[degree - 1]) + "+"; break;
                case Quality::sus2:
                case Quality::sus4: option.numeral = upper[degree - 1]; break;
            }
            options.push_back (option);
        }
        return options;
    }

    Chord homeChord (int key, int scale)
    {
        const auto options = diatonicChords (key, scale);
        Chord chord;
        chord.root = options.front().root;
        chord.quality = options.front().quality;
        chord.length = Engine::stepsPerBar;
        return chord;
    }

    int bassNote (const Chord& chord)
    {
        return 36 + pitchClass (chord.root);
    }

    std::vector<LibraryEntry> library()
    {
        std::vector<LibraryEntry> result;
        for (const auto& entry : entries())
        {
            LibraryEntry e;
            e.name = juce::String::fromUTF8 (entry.name);
            e.numerals = entry.chords;
            e.feel = entry.feel;
            e.minorKey = entry.minorKey;
            e.length = (int) parse (entry.chords).size();
            e.sameShape = entry.sameShape;
            result.push_back (e);
        }
        return result;
    }

    Progression generate (const Engine::Settings& settings, juce::int64 seed)
    {
        Progression progression;
        progression.settings = settings;
        progression.seed = seed;
        progression.scale = settings.scaleChoice == 0 ? Engine::scaleForMood (settings.mood, seed)
                                                      : juce::jlimit (1, Engine::numScaleChoices - 1, settings.scaleChoice);

        const int parent = parentIndex (progression.scale);
        const auto& scale = Engine::scaleIntervals (parent);
        const bool minorKey = degreeOffset (scale, 2) == 3;
        const int style = juce::jlimit (0, 3, settings.style);
        const int mood = juce::jlimit (0, 2, settings.mood);
        const int loopChords = settings.loopLength <= 1 ? 1 : settings.loopLength <= 2 ? 2 : settings.loopLength <= 4 ? 4 : 8;
        juce::Random rng (Engine::mixSeed (seed, 3));

        // 1. Pick a progression from the library that works in this scale, weighted by
        //    Style and Mood. Eight-chord loops start from a four-chord one.
        struct Candidate
        {
            const Entry* entry;
            std::vector<Slot> slots;
            float weight;
        };

        const auto collect = [&] (int length) {
            std::vector<Candidate> pool;
            for (const auto& entry : entries())
            {
                auto slots = parse (entry.chords);
                if ((int) slots.size() == length && entryFits (entry, slots, parent, minorKey))
                    pool.push_back ({ &entry, slots, entry.moods[(size_t) mood] * entry.styles[(size_t) style] });
            }

            // Nothing suits this mood and style here? Then anything that fits the scale
            bool anyWeight = false;
            for (const auto& c : pool)
                anyWeight = anyWeight || c.weight > 0.0f;
            if (! anyWeight)
                for (auto& c : pool)
                    c.weight = 1.0f;

            std::vector<Candidate> usable;
            for (const auto& c : pool)
                if (c.weight > 0.0f)
                    usable.push_back (c);
            return usable;
        };

        const int baseChords = juce::jmin (4, loopChords);
        auto pool = collect (baseChords);
        bool cutShort = false;
        if (pool.empty() && baseChords == 2)
        {
            pool = collect (4); // no two-chord loop for this scale: the start of a four-chord one
            cutShort = true;
        }

        std::vector<Slot> loop;
        if (const auto* choice = pickWeighted (pool, rng))
        {
            loop = choice->slots;
            if (cutShort)
                loop.resize (2);
            progression.patternName = juce::String::fromUTF8 (choice->entry->name);
            progression.feel = choice->entry->feel;
            progression.sameShape = choice->entry->sameShape;
        }
        else
        {
            loop.assign ((size_t) baseChords, Slot { 0, diatonicQuality (scale, 1) });
            progression.patternName = "One-chord vamp";
            progression.feel = "Hypnotic";
        }

        // 2. Fresh but not random. Dark borrows iv or bVI in a major key; otherwise,
        //    sometimes, one chord is swapped for one that does the same job.
        juce::StringArray changes;
        if (! progression.sameShape && loop.size() >= 2)
        {
            const bool alreadyDark = std::find (loop.begin(), loop.end(), Slot { 5, Quality::minor }) != loop.end()
                                  || std::find (loop.begin(), loop.end(), Slot { 8, Quality::major }) != loop.end();
            const float darkRoll = rng.nextFloat(), swapRoll = rng.nextFloat();

            juce::String change;
            if (mood == 1 && ! minorKey && parent == 1 && ! alreadyDark && loop.size() >= 4 && darkRoll < 0.5f)
                change = darken (loop);
            if (change.isEmpty() && swapRoll < 0.3f)
                change = swapOne (loop, 1, (int) loop.size(), minorKey, parent, rng);
            if (change.isNotEmpty())
                changes.add (change);
        }

        // 3. Eight chords: the four again, and second time round a turnaround home
        //    (a common ending, when the loop starts on the home chord) or one safe swap
        if (loopChords == 8 && loop.size() == 4)
        {
            auto eight = loop;
            eight.insert (eight.end(), loop.begin(), loop.end());

            juce::String change;
            if (loop.front().offset == 0 && ! progression.sameShape)
                change = addEnding (eight, minorKey, parent, rng);
            if (change.isEmpty() && ! progression.sameShape)
            {
                change = swapOne (eight, 5, 8, minorKey, parent, rng);
                if (change.isEmpty())
                    change = changeNearEnd (eight, minorKey, parent);
                if (change.isNotEmpty())
                    change = "second time round, " + change;
            }
            if (change.isNotEmpty())
                changes.add (change);
            loop = eight;
        }
        progression.variation = changes.joinIntoString ("; ");

        // 4. Colour each chord: Style, Mood and Soul colour, only ever adding notes
        //    from the scale. Chord memory copies the first chord's shape to every chord.
        auto colour = colourFor (settings);
        if (progression.sameShape)
            colour.seventh = 1.0f;

        std::vector<Chord> chordLoop;
        for (size_t i = 0; i < loop.size(); ++i)
        {
            Chord chord;
            chord.root = pitchClass (settings.key + loop[i].offset);
            chord.quality = loop[i].quality;

            if (progression.sameShape && i > 0)
            {
                chord.quality = chordLoop.front().quality;
                chord.seventh = chordLoop.front().seventh;
                chord.upper = chordLoop.front().upper;
            }
            else if (i >= 4 && loop[i] == loop[i - 4])
            {
                chord = chordLoop[i - 4]; // second time round, the same chord sounds the same
            }
            else
            {
                colourChord (chord, loop[i], colour, scale, i == 0, rng);
            }

            chord.spread = colour.spread;
            chordLoop.push_back (chord);
        }

        // 5. Place the loop: one held chord per bar, repeating to fill the bars. When
        //    the loop is longer than the bars, chords get shorter, down to half a bar.
        const int bars = juce::jmax (1, settings.bars);
        const int total = bars * Engine::stepsPerBar;
        const int loopSize = (int) chordLoop.size();
        const int length = loopSize <= bars ? Engine::stepsPerBar : juce::jmax (Engine::stepsPerBar / 2, total / loopSize);
        const int count = juce::jmax (loopSize, total / length);

        for (int i = 0; i < count; ++i)
        {
            Chord chord = chordLoop[(size_t) (i % loopSize)];
            chord.length = length;
            progression.chords.push_back (chord);
        }

        relayout (progression);
        revoice (progression);
        return progression;
    }

    std::vector<Engine::Note> chordNotes (const Progression& progression)
    {
        std::vector<Engine::Note> notes;
        for (const auto& chord : progression.chords)
            for (int pitch : chord.voicing)
                notes.push_back ({ chord.start, chord.length, pitch, 90 });
        return notes;
    }

    std::vector<Engine::Note> bassNotes (const Progression& progression)
    {
        std::vector<Engine::Note> notes;
        for (const auto& chord : progression.chords)
            notes.push_back ({ chord.start, chord.length, bassNote (chord), 100 });
        return notes;
    }
    //==============================================================================
    // The Swap menu
    namespace
    {
        int sharedNotes (const Chord& a, const Chord& b)
        {
            int shared = 0;
            for (int x : triad (a.quality))
                for (int y : triad (b.quality))
                    if (pitchClass (a.root + x) == pitchClass (b.root + y))
                        ++shared;
            return shared;
        }

        bool holdsTriad (const std::vector<int>& scale, int semitonesAboveKey, Quality quality)
        {
            for (int tone : triad (quality))
                if (! inScale (scale, semitonesAboveKey + tone))
                    return false;
            return true;
        }

        // The swapped-in chord keeps the old one's colour where it fits: its 7th and its
        // 9th, 11th or 13th, only from the scale the new chord comes from. That's the key's
        // own scale, or for a borrowed chord the first parallel scale that holds it.
        void carryColour (Chord& to, const Chord& from, int key, int parent)
        {
            to.seventh = Seventh::none;
            to.upper = Upper::none;
            if (from.seventh == Seventh::none && from.upper == Upper::none)
                return;

            const int offset = pitchClass (to.root - key);
            const std::vector<int>* source = nullptr;
            for (int s : { parent, 1, 5, 8, 4, 7, 3, 9 }) // own, major, minor, Dorian, Mixolydian, harmonic minor, Lydian, Phrygian
                if (holdsTriad (Engine::scaleIntervals (s), offset, to.quality))
                {
                    source = &Engine::scaleIntervals (s);
                    break;
                }
            if (source == nullptr)
                return;

            const auto has = [&] (int semitonesAboveRoot) { return inScale (*source, offset + semitonesAboveRoot); };

            if (from.seventh != Seventh::none)
            {
                switch (to.quality)
                {
                    case Quality::major:
                    case Quality::sus2:
                    case Quality::sus4: to.seventh = has (11) ? Seventh::major7 : has (10) ? Seventh::minor7 : Seventh::none; break;
                    case Quality::minor:
                    case Quality::diminished: to.seventh = has (10) ? Seventh::minor7 : Seventh::none; break;
                    case Quality::augmented: break;
                }
            }

            if (from.upper != Upper::none && has (2))
            {
                if (from.upper == Upper::ninth || (from.upper == Upper::eleventh && has (5)) || (from.upper == Upper::thirteenth && has (9)))
                    to.upper = from.upper;
                else
                    to.upper = Upper::ninth;
            }
        }

        // The borrowed chords songs use most (de Clercq and Temperley, Hooktheory), by
        // how they sound and how much they surprise. Offsets are above the key note.
        struct Twist
        {
            int offset;
            Quality quality;
            const char* feel;
            int surprise;
        };

        const std::vector<Twist>& twistsFor (bool minorKey)
        {
            using Q = Quality;
            static const std::vector<Twist> major {
                { 10, Q::major, "Rock swagger", 1 },     // bVII
                { 5, Q::minor, "Sad, tender", 2 },       // iv
                { 8, Q::major, "Big, cinematic", 2 },    // bVI
                { 9, Q::major, "Lifting, euphoric", 2 }, // VI
                { 4, Q::major, "Yearning", 2 },          // III
                { 2, Q::major, "Bright, floating", 2 },  // II
                { 3, Q::major, "Bold, unexpected", 3 },  // bIII
                { 0, Q::minor, "Sudden shadow", 3 },     // i
            };
            static const std::vector<Twist> minor {
                { 7, Q::major, "Strong pull home", 1 }, // V
                { 5, Q::major, "Hopeful", 2 },          // IV
                { 1, Q::major, "Dark, tense", 3 },      // bII
                { 0, Q::major, "Ends bright", 3 },      // I
            };
            return minorKey ? minor : major;
        }
    }

    juce::String surpriseDots (int surprise)
    {
        const auto on = juce::String::fromUTF8 ("\xe2\x97\x8f"), off = juce::String::fromUTF8 ("\xe2\x97\x8b");
        juce::String dots;
        for (int i = 1; i <= 3; ++i)
            dots << (i <= juce::jlimit (1, 3, surprise) ? on : off);
        return dots;
    }

    std::vector<SwapOption> swapOptions (const Chord& chord, int key, int scale)
    {
        const int parent = parentIndex (scale);
        const auto& parentNotes = Engine::scaleIntervals (parent);
        const bool minorKey = degreeOffset (parentNotes, 2) == 3;

        const auto make = [&] (int root, Quality quality) {
            Chord c = chord; // length, inversion, octave and spread stay
            c.root = pitchClass (root);
            c.quality = quality;
            c.voicing.clear();
            carryColour (c, chord, key, parent);
            return c;
        };
        const auto isSame = [&] (const Chord& c) { return c.root == pitchClass (chord.root) && c.quality == chord.quality; };

        std::vector<SwapOption> result;

        // Safe swaps: the key's own chords that share two notes with this one
        for (const auto& option : diatonicChords (key, scale))
        {
            if (option.quality == Quality::diminished || option.quality == Quality::augmented)
                continue;

            SwapOption swap;
            swap.chord = make (option.root, option.quality);
            if (isSame (swap.chord) || sharedNotes (swap.chord, chord) < 2)
                continue;

            swap.numeral = numeral (swap.chord, key);
            swap.sameJob = true;
            if (pitchClass (option.root - key) == 0)
                swap.feel = "Settles home";
            else if (option.quality == Quality::minor && chord.quality != Quality::minor)
                swap.feel = "Same job, softer";
            else if (option.quality == Quality::major && chord.quality != Quality::major)
                swap.feel = "Same job, brighter";
            else
                swap.feel = "Same job, new colour";
            result.push_back (swap);
        }

        // Twists: borrowed chords, the least surprising first, then those that do the
        // same job as the chord they replace
        std::vector<SwapOption> twists;
        for (const auto& t : twistsFor (minorKey))
        {
            SwapOption swap;
            swap.chord = make (key + t.offset, t.quality);
            if (isSame (swap.chord) || ! isBorrowed (swap.chord, key, scale))
                continue;

            swap.numeral = numeral (swap.chord, key);
            swap.feel = t.feel;
            swap.twist = true;
            swap.sameJob = sharedNotes (swap.chord, chord) >= 2;
            swap.surprise = t.surprise;
            twists.push_back (swap);
        }
        std::stable_sort (twists.begin(), twists.end(), [] (const SwapOption& a, const SwapOption& b) {
            return a.surprise != b.surprise ? a.surprise < b.surprise : (a.sameJob && ! b.sameJob);
        });

        result.insert (result.end(), twists.begin(), twists.end());
        return result;
    }
    //==============================================================================
    // Copy loop
    int loopToCopy (const Progression& progression)
    {
        const int count = (int) progression.chords.size();
        return progression.copiedLoop > 0 ? juce::jmin (progression.copiedLoop, count) : count;
    }

    namespace
    {
        bool appendChords (Progression& progression, std::vector<Chord> extra)
        {
            int extraSteps = 0;
            for (const auto& chord : extra)
                extraSteps += chord.length;

            Progression longer = progression;
            longer.copiedLoop = loopToCopy (progression);
            longer.chords.insert (longer.chords.end(), extra.begin(), extra.end());
            relayout (longer);
            if (extra.empty() || longer.totalSteps() > maxBars * Engine::stepsPerBar)
                return false;

            revoice (longer);
            progression = std::move (longer);
            return true;
        }
    }

    bool addLoop (Progression& progression)
    {
        const auto& chords = progression.chords;
        return appendChords (progression, { chords.begin(), chords.begin() + loopToCopy (progression) });
    }

    bool doubleEverything (Progression& progression)
    {
        return appendChords (progression, progression.chords);
    }
    juce::int64 fingerprint (const Progression& progression)
    {
        juce::uint64 hash = 1469598103934665603ULL; // FNV-1a
        const auto add = [&hash] (int value) { hash = (hash ^ (juce::uint64) (juce::uint32) value) * 1099511628211ULL; };
        add (progression.settings.key);
        add (progression.scale);
        for (const auto& chord : progression.chords)
        {
            add (chord.root);
            add ((int) chord.quality);
            add ((int) chord.seventh);
            add ((int) chord.upper);
            add (chord.start);
            add (chord.length);
        }
        return hash == 0 ? 1 : (juce::int64) hash;
    }
    //==============================================================================
    // Lock and reroll
    bool hasLockedChords (const Progression& progression)
    {
        for (const auto& chord : progression.chords)
            if (chord.locked)
                return true;
        return false;
    }

    Progression reroll (const Progression& current, const Engine::Settings& settings, juce::int64 seed)
    {
        Progression p = current;
        p.seed = seed;

        // Same key, scale choice and mood: stay in the scale the locked chords came from
        const auto& old = current.settings;
        if (! (old.key == settings.key && old.scaleChoice == settings.scaleChoice && old.mood == settings.mood))
            p.scale = settings.scaleChoice == 0 ? Engine::scaleForMood (settings.mood, seed)
                                                : juce::jlimit (1, Engine::numScaleChoices - 1, settings.scaleChoice);
        p.settings = settings;
        p.edited = true; // shaped by you: the strip shows numerals, not a library name
        p.patternName = {};
        p.feel = {};
        p.variation = {};
        p.sameShape = false;

        const int n = (int) p.chords.size();
        if (n == 0)
            return p;

        const int key = settings.key;
        const int parent = parentIndex (p.scale);
        const auto& scale = Engine::scaleIntervals (parent);
        const bool minorKey = degreeOffset (scale, 2) == 3;
        const auto colour = colourFor (settings);
        juce::Random rng (Engine::mixSeed (seed, 7));

        const auto slotOf = [key] (const Chord& chord) {
            const auto q = chord.quality == Quality::sus2 || chord.quality == Quality::sus4 ? Quality::major : chord.quality;
            return Slot { pitchClass (chord.root - key), q };
        };

        // What can go in: the key's own chords (no diminished or augmented), and in the
        // plain major and minor scales the common borrowed ones, less often
        struct Candidate
        {
            Slot slot;
            float weight;
        };
        std::vector<Candidate> candidates;
        for (int degree = 1; degree <= 7; ++degree)
        {
            const auto q = diatonicQuality (scale, degree);
            if (q == Quality::major || q == Quality::minor)
                candidates.push_back ({ Slot { degreeOffset (scale, degree - 1) % 12, q }, 1.0f });
        }
        if (isPlainParent (parent))
            for (int offset = 0; offset < 12; ++offset)
                for (auto q : { Quality::major, Quality::minor })
                {
                    const Slot s { offset, q };
                    if (! slotInScale (scale, s) && borrowAllowed (minorKey, s))
                        candidates.push_back ({ s, 0.3f });
                }

        // The loop to reroll: a copied loop's first loop, else the repeating pattern
        const int loop = juce::jlimit (1, n, current.copiedLoop > 0 ? current.copiedLoop : loopLength (current));

        for (int i = 0; i < loop; ++i)
        {
            auto& chord = p.chords[(size_t) i];
            if (chord.locked)
                continue;

            const Slot oldSlot = slotOf (current.chords[(size_t) i]);
            Slot previous {};
            bool hasPrevious = false;
            if (i > 0)
            {
                previous = slotOf (p.chords[(size_t) (i - 1)]);
                hasPrevious = true;
            }
            else if (p.chords[(size_t) (loop - 1)].locked && loop > 1)
            {
                previous = slotOf (p.chords[(size_t) (loop - 1)]); // round the loop
                hasPrevious = true;
            }

            const auto& following = p.chords[(size_t) ((i + 1) % loop)];
            const bool hasNext = following.locked && loop > 1;
            const Slot next = slotOf (following);

            struct Option
            {
                Slot slot;
                float weight;
            };
            std::vector<Option> options;
            for (const auto& c : candidates)
            {
                float w = c.weight;
                if (i == 0 && c.slot.offset == 0)
                    w *= 3.0f; // loops usually start at home
                if (hasPrevious)
                    w *= moveWeight (previous, c.slot) * (c.slot == previous ? 0.15f : 1.0f);
                if (hasNext)
                    w *= moveWeight (c.slot, next) * (c.slot == next ? 0.15f : 1.0f);
                if (c.slot == oldSlot)
                    w *= 0.3f; // a reroll should change something
                options.push_back ({ c.slot, w });
            }

            const auto* choice = pickWeighted (options, rng);
            if (choice == nullptr)
                continue;

            Chord fresh;
            fresh.root = pitchClass (key + choice->slot.offset);
            fresh.quality = choice->slot.quality;
            fresh.start = chord.start;
            fresh.length = chord.length;
            colourChord (fresh, choice->slot, colour, scale, i == 0, rng);
            fresh.spread = colour.spread;
            chord = fresh;
        }

        // The copies follow the first loop, apart from their own locked chords
        for (int i = loop; i < n; ++i)
        {
            auto& chord = p.chords[(size_t) i];
            if (chord.locked)
                continue;
            const auto& source = p.chords[(size_t) (i % loop)];
            const int start = chord.start, length = chord.length;
            chord = source;
            chord.locked = false;
            chord.start = start;
            chord.length = length;
        }

        relayout (p);
        revoice (p);
        return p;
    }
}
