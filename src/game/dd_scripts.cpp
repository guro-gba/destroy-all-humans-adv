// Overworld event scripts (all characters are original to this fan game).
#include "dd_app.h"
#include "dd_dialogue.h"
#include "dd_world_data.h"

namespace dd
{

namespace
{
    constexpr const char* HATTORI = "Mr. Hattori";
    constexpr const char* TETSU = "Tetsu";
    constexpr const char* RIN = "Rin";

    void hattori(Dialogue& d)
    {
        if(!has_flag(FLAG_MET_HATTORI))
        {
            d.say(HATTORI, P_HATTORI, E_HAPPY, "Well, well! Aren't you the kid who used to buy Fallen Empires packs here when this was still a toy store?");
            d.say(HATTORI, P_HATTORI, E_NEUTRAL, "Twenty-two now? Time flies. These days it's all cards. Urza's Saga came out this week and I can't keep it on the shelves.");
            d.say(HATTORI, P_HATTORI, E_NEUTRAL, "Still have a deck? ...A shoebox of commons doesn't count.");
            d.say(HATTORI, P_HATTORI, E_HAPPY, "Here. A green-white deck I built for newcomers. Elves, bears, a couple of knights. Honest cards. Take it.");
            d.narrate("You received the HOMETOWN STARTER deck! (60 cards)");
            set_flag(FLAG_MET_HATTORI);
            d.say(HATTORI, P_HATTORI, E_NEUTRAL, "Press START any time to look through your deck or the card binder. The binder has every card printed up to Urza's Saga.");
            d.say(HATTORI, P_HATTORI, E_HAPPY, "Now go find someone to play. The redhead by the tables has been pestering everyone all morning.");
            return;
        }
        if(has_flag(FLAG_BEAT_TETSU))
        {
            d.say(HATTORI, P_HATTORI, E_HAPPY, "You beat Tetsu? Ha! He'll be talking about that one until autumn.");
            d.say(HATTORI, P_HATTORI, E_NEUTRAL, "If you want a real test, try Shirase over there. Blue mage. Says 'no' to everything, including my prices.");
            return;
        }
        d.say(HATTORI, P_HATTORI, E_NEUTRAL, "Tip from an old man: Tetsu attacks with everything, every turn. Keep a blocker back and let him run into it.");
    }

    void tetsu(Dialogue& d, bool post_battle)
    {
        if(post_battle)
        {
            if(app.last_result == 0)
            {
                bool first = !has_flag(FLAG_BEAT_TETSU);
                set_flag(FLAG_BEAT_TETSU);
                d.say(TETSU, P_TETSU, E_FIRED, "No way! My goblins! I had you next turn, I swear!");
                d.say(TETSU, P_TETSU, E_HAPPY, first ? "...Okay. Okay, that was a real game. You're not a total scrub. Rematch whenever, got it?"
                                                     : "Again?! Fine. I'm tuning the deck tonight. You'll see.");
            }
            else if(app.last_result == 1)
            {
                set_flag(FLAG_LOST_TO_TETSU);
                d.say(TETSU, P_TETSU, E_HAPPY, "HA! Goblins win again! Speed kills, newbie!");
                d.say(TETSU, P_TETSU, E_NEUTRAL, "Come back when you've figured out how to block. I'll be right here.");
            }
            else
            {
                d.say(TETSU, P_TETSU, E_FIRED, "A draw? That doesn't count! Nobody won! Again!");
            }
            return;
        }
        if(!has_flag(FLAG_MET_TETSU))
        {
            set_flag(FLAG_MET_TETSU);
            d.say(TETSU, P_TETSU, E_HAPPY, "Hey! Fresh face! Name's Tetsu Hayami, fastest red deck in Hoshigaoka.");
            d.say(TETSU, P_TETSU, E_NEUTRAL, "Everybody here wants to sit around drawing cards and countering stuff. Boring! Turn one goblin, turn two goblin, turn four you're dead. That's Magic.");
        }
        if(!has_flag(FLAG_MET_HATTORI))
        {
            d.say(TETSU, P_TETSU, E_NEUTRAL, "You don't even have a deck? Go bug old man Hattori at the counter. He hands out starters to newbies.");
            return;
        }
        d.say(TETSU, P_TETSU, E_HAPPY, "You've got a deck now, right? Then sit down. Best of one, twenty life, no take-backs!");
        if(d.ask_yes_no("Duel!", "Not now"))
        {
            d.say(TETSU, P_TETSU, E_FIRED, "Alright! Shuffle up!");
            app.pending_battle = OPP_TETSU;
        }
        else
        {
            d.say(TETSU, P_TETSU, E_NEUTRAL, "Chicken! ...I mean, take your time. I'll be here.");
        }
    }

    void rin(Dialogue& d)
    {
        if(!has_flag(FLAG_MET_RIN))
        {
            set_flag(FLAG_MET_RIN);
            d.say(RIN, P_RIN, E_NEUTRAL, "...Rin Shirase. I'm building a deck, so please keep it short.");
        }
        if(!has_flag(FLAG_BEAT_TETSU))
        {
            d.say(RIN, P_RIN, E_NEUTRAL, "A match? No. If you can't get past Tetsu, there's nothing for me to learn from you.");
            d.say(RIN, P_RIN, E_HAPPY, "Beat him first. Then we can talk.");
            return;
        }
        d.say(RIN, P_RIN, E_HAPPY, "So you beat Tetsu. Not bad.");
        d.say(RIN, P_RIN, E_NEUTRAL, "My deck isn't finished. I'm still waiting on a few cards from Urza's Saga. Come back later, and bring something better than bears.");
        d.narrate("(Rin's duel is coming in a future update.)");
    }
}

void run_script(world::ScriptId id, Dialogue& d, int npc_index)
{
    using namespace world;
    switch(id)
    {
    case SCRIPT_HATTORI: hattori(d); break;
    case SCRIPT_TETSU: tetsu(d, npc_index == -2); break;
    case SCRIPT_RIN: rin(d); break;
    case SCRIPT_KID:
        d.say("Kid", P_NONE, E_NEUTRAL, "My brother says Tolarian Academy is broken and they're gonna have to ban it. You can't ban a card that's brand new, right? ...Right?");
        break;
    case SCRIPT_NEIGHBOR:
        d.say("Mrs. Ogura", P_NONE, E_NEUTRAL, "Oh, you're back home! Your mother says you spend all day at that card shop now. At least it's air-conditioned, I suppose.");
        break;
    case SCRIPT_HOME_DOOR:
        d.narrate(has_flag(FLAG_MET_HATTORI) ? "Home. Mom is watching a variety show. You have a deck to play. Not now."
                                             : "Home. Your old shoebox of cards is in the closet. Half of them are basic lands.");
        break;
    case SCRIPT_SHOP_SIGN: d.narrate("DUEL DAYS - Cards, Games & Hobby. Friday Night Magic from 6 PM."); break;
    case SCRIPT_VENDING: d.narrate("A vending machine. Melon soda: 120 yen. The evening air smells like rain."); break;
    case SCRIPT_BUS_STOP: d.narrate("Bus stop. Next bus to the station: 14:52. It's always late."); break;
    case SCRIPT_LAMP: d.narrate("A street lamp covered in stickers. One says URZA'S SAGA PRERELEASE - OCT 1998."); break;
    case SCRIPT_HOUSE_A: d.narrate("The Tanaka house. Their dog barks at you through the fence."); break;
    case SCRIPT_HOUSE_B: d.narrate("A quiet house with wind chimes on the porch."); break;
    case SCRIPT_POSTER: d.narrate("A poster: 'The Thran are coming. URZA'S SAGA.' Someone has drawn a mustache on it."); break;
    case SCRIPT_SHELF: d.narrate("Shelves of booster boxes: Tempest, Stronghold, Exodus, Urza's Saga. Fifth Edition starters are on sale."); break;
    case SCRIPT_CASE: d.narrate("The glass case. A Shivan Dragon, a Serra Angel and a very expensive Lion's Eye Diamond. You can only look."); break;
    default: break;
    }
}

}
