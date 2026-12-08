// Duel Days '98 - rules engine. Portable C++ (no Butano), so it can be tested
// natively with AI-vs-AI simulations. Player decisions go through Controller.
#ifndef DD_GAME_H
#define DD_GAME_H

#include "dd_carddb.h"

namespace dd
{

constexpr int MAX_OBJ = 200;
constexpr int MAX_ZONE = 100;
constexpr int MAX_BF = 96;
constexpr int MAX_STACK = 24;
constexpr int MAX_OPTS = 120;
constexpr int MAX_TRIG = 24;
constexpr int MAX_DECK = 80;
constexpr int NO_OBJ = -1;

// Target encoding: >= 0 object, PLAYER_TGT(p) for players.
constexpr int16_t player_tgt(int p) { return int16_t(-2 - p); }
constexpr bool is_player_tgt(int t) { return t <= -2; }
constexpr int tgt_player(int t) { return -2 - t; }

enum Zone : uint8_t { Z_NONE, Z_LIBRARY, Z_HAND, Z_BATTLEFIELD, Z_GRAVEYARD, Z_EXILE, Z_STACK };

enum Step : uint8_t
{
    ST_UNTAP, ST_UPKEEP, ST_DRAW, ST_MAIN1, ST_BEGIN_COMBAT, ST_ATTACKERS, ST_BLOCKERS,
    ST_FIRST_DAMAGE, ST_DAMAGE, ST_END_COMBAT, ST_MAIN2, ST_END, ST_CLEANUP
};

struct Obj
{
    int16_t card;
    uint8_t owner;
    uint8_t controller;     // cached, recomputed by update_control()
    uint8_t base_ctrl;      // controller before control-changing auras
    uint8_t zone;
    bool tapped;
    bool token;
    bool attacking;
    bool blocked;            // attacker became blocked
    bool phased_out;
    uint8_t ready_mask;      // bit p: under p's control since p's turn began
    int8_t counters;         // net +1/+1 counters (negative = -1/-1)
    uint8_t misc_counters;   // age / charge / etc.
    int16_t damage;
    int16_t attached_to;     // auras
    int16_t blocking;        // attacker being blocked
    int8_t eot_power;
    int8_t eot_tough;
    uint32_t eot_kw;
    int8_t set_power;        // OP_SET_PT until end of turn (-128 none)
    int8_t set_tough;
    uint8_t regen;
    int16_t prevent;
    int16_t x_value;
    uint8_t used_mask;       // once-per-turn activations
    uint8_t chosen_color;
    bool cant_block_eot;
    bool deathtouch_marked;
    bool echo_due;
    uint16_t order;          // battlefield entry order
    uint16_t zone_change;    // increments on every zone change
};

struct Player
{
    int16_t life;
    uint8_t pool[MANA_TYPES];
    bool land_played;
    bool lost;
    bool drew_from_empty;
    uint8_t poison;
    int16_t prevent;
    uint8_t delayed_draws;
    int16_t lib[MAX_ZONE];  int lib_n;   // top = lib[lib_n-1]
    int16_t hand[MAX_ZONE]; int hand_n;
    int16_t gy[MAX_ZONE];   int gy_n;
    int16_t ex[MAX_ZONE];   int ex_n;
};

enum : uint8_t { SI_SPELL, SI_ABILITY, SI_TRIGGER };

struct StackItem
{
    uint8_t kind;
    uint8_t controller;
    int16_t src;
    uint16_t src_change;     // zone_change of src when put on stack
    int16_t ability;         // global ability index, -1 for permanent spells
    int16_t tgt[2];
    uint16_t tgt_change[2];
    int16_t x;
    int16_t trig_player;
    int16_t trig_obj;
    int16_t trig_amount;
    bool buyback;
    bool countered;
};

// ---------------------------------------------------------------- decisions

enum DecisionType : uint8_t
{
    D_PRIORITY,   // pick one option (or pass)
    D_TARGET,     // pick one target option
    D_ATTACKERS,  // multi-select: out[i] = 1 if option i attacks
    D_BLOCKERS,   // out[i] = attacker obj blocked by blocker option i, or -1
    D_CARD,       // pick `count` options (cards) from list
    D_YESNO,      // opts[0] = yes, opts[1] = no
    D_NUMBER,     // pick option (value in a)
    D_MODE,       // pick spell mode
    D_COLOR,      // pick color option (a = color bit)
    D_MULLIGAN    // yes = mulligan, no = keep
};

enum OptionKind : uint8_t
{
    O_PASS, O_PLAY_LAND, O_CAST, O_ACTIVATE, O_TARGET, O_CARD, O_YES, O_NO,
    O_NUMBER, O_MODE, O_COLOR, O_CREATURE
};

struct Option
{
    uint8_t kind;
    int16_t a;      // object / target / value
    int16_t b;      // ability index etc.
};

struct Decision
{
    DecisionType type;
    uint8_t player;
    int16_t source;          // object the decision is about (or -1)
    int16_t ability;
    const char* prompt;
    int count;               // for D_CARD: how many to pick
    int nopts;
    Option opts[MAX_OPTS];
    // for D_BLOCKERS: attackers list
    int natk;
    int16_t atk[MAX_BF];
};

class Game;

class Controller
{
public:
    virtual ~Controller() = default;
    // Fill out[]; return number of entries written. For single choices write
    // the chosen option index in out[0].
    virtual int choose(Game& game, const Decision& d, int* out) = 0;
};

enum EventType : uint8_t
{
    EV_MESSAGE, EV_PHASE, EV_DRAW, EV_CAST, EV_RESOLVE, EV_DAMAGE, EV_LIFE,
    EV_DIES, EV_ZONE, EV_ATTACK, EV_BLOCK, EV_GAME_OVER, EV_TURN, EV_BOARD
};

struct Event
{
    EventType type;
    int16_t player;
    int16_t obj;
    int16_t amount;
    const char* text;
};

class Observer
{
public:
    virtual ~Observer() = default;
    virtual void event(Game& game, const Event& e) = 0;
};

// ---------------------------------------------------------------- game

class Game
{
public:
    Obj obj[MAX_OBJ];
    int obj_n = 0;
    Player pl[2];
    int16_t bf[MAX_BF];
    int bf_n = 0;
    StackItem stack[MAX_STACK];
    int stack_n = 0;

    Controller* ctl[2] = { nullptr, nullptr };
    Observer* obs = nullptr;

    int turn = 0;
    uint8_t active = 0;
    uint8_t priority_player = 0;
    Step step = ST_UNTAP;
    bool over = false;
    int winner = -1;
    bool fog = false;
    uint16_t order_counter = 0;
    int actions_this_turn = 0;
    int max_turns = 200;

    void setup(const int16_t* deck0, int n0, const int16_t* deck1, int n1, uint32_t seed, int first_player);
    void run();

    // ---- queries (used by AI and UI)
    const CardDef& def(int o) const { return g_cards[obj[o].card]; }
    int power(int o) const;
    int toughness(int o) const;
    uint32_t keywords(int o) const;
    uint8_t colors(int o) const;
    uint16_t types(int o) const;
    bool is_creature(int o) const { return types(o) & TY_CREATURE; }
    bool is_land(int o) const { return types(o) & TY_LAND; }
    int ctrl(int o) const { return obj[o].controller; }
    bool can_attack_now(int o) const;
    bool matches(int o, const Filter& f, int you, int self) const;
    int opp(int p) const { return 1 - p; }
    bool summoning_sick(int o) const;
    int count_lands(int p) const;
    int available_mana(int p) const;
    bool spell_on_stack() const { return stack_n > 0; }
    bool can_pay(int p, const Mana& cost, int x, int exclude_obj) const;
    bool ability_activatable(int o, int ab_index, int p) const;
    bool card_castable(int p, int o) const;
    int legal_targets(int p, const Target& t, int src, int16_t* out, int max) const;
    bool target_legal(int p, const Target& t, int src, int16_t tgt) const;
    int max_x(int p, const Mana& cost, int exclude) const;
    int threat_value(int o) const;
    void describe_target(int16_t tgt, char* buf, int n) const;
    const char* step_name() const;

    uint32_t rand_u32();

    // event log line used by observers
    char msg[96];

private:
    uint32_t rng_ = 1;
    int triggers_n_ = 0;
    StackItem triggers_[MAX_TRIG];
    uint8_t fs_dealt_[MAX_OBJ];

    // setup / zones
    int new_obj(int card, int owner);
    void zone_remove(int o);
    void move_to(int o, Zone z, bool to_top = true);
    void shuffle(int p);
    void draw(int p, int n);
    void mulligans();

    // turn structure
    void take_turn();
    void untap_step();
    void upkeep_step();
    void draw_step();
    void main_phase();
    void combat_phase();
    void end_step();
    void cleanup_step();
    void set_step(Step s);

    // priority / stack
    void priority_loop(bool main_phase);
    bool give_priority(int p, bool sorcery_ok);
    void resolve_top();
    void flush_triggers();
    void check_sba();
    void update_control();

    // actions
    bool do_play_land(int p, int o);
    bool do_cast(int p, int o, int ability_override);
    bool do_activate(int p, int o, int ab);
    bool choose_targets(int p, int src, const Ability& ab, StackItem& si, bool optional_cancel);
    bool pay_cost(int p, const Mana& cost, int x, int exclude_obj);
    bool pay_mana_auto(int p, const Mana& cost, int x, int exclude_obj, bool commit);
    bool pay_extra_costs(int p, int src, const Ability& ab, bool commit);
    void activate_mana_ability(int p, int o, int ab, int color_choice);

    // effects
    void resolve_ability(StackItem& si, const Ability& ab);
    void run_effect(StackItem& si, const Effect& e, int self);
    void resolve_ref(StackItem& si, int ref, int self, int16_t* out, int& n);
    int amount(StackItem& si, int8_t v, const Effect& e, int self);
    void deal_damage(int src, int16_t tgt, int amount, bool combat);
    void destroy(int o, bool no_regen);
    void sacrifice(int o);
    void gain_life(int p, int n);
    void lose_life(int p, int n);
    void discard(int p, int n, bool random);
    void create_token(int card, int p, int n);
    void enter_battlefield(int o, int controller, bool tapped);
    void leave_battlefield(int o);
    void queue_trigger(int src, int ability, int controller, int trig_player, int trig_obj, int amount);
    void fire_triggers(uint8_t trig, int self_obj, int trig_player, int trig_obj, int amount);
    void fire_global_triggers(uint8_t trig, int event_obj, int trig_player, int amount);

    // combat
    void declare_attackers();
    void declare_blockers();
    void combat_damage(bool first_strike);
    bool has_first_strike_combat() const;
public:
    bool can_block(int blocker, int attacker) const;
private:

    // decisions
    int ask(Decision& d, int* out);
    int ask_one(Decision& d);
    bool ask_yesno(int p, const char* prompt, int src);
    int choose_card_from(int p, const int16_t* list, int n, const char* prompt, int src, bool optional);

    void emit(EventType t, int player, int o, int amount);
    void log(const char* a, const char* b = nullptr, const char* c = nullptr, const char* d = nullptr);
    void game_over_check();
};

// small string helpers (no libc formatting on GBA)
void str_copy(char* dst, const char* src, int n);
void str_cat(char* dst, const char* src, int n);
void str_cat_int(char* dst, int v, int n);
int str_len(const char* s);

}

#endif
