#include "dd_app.h"
namespace dd {
void run_battle(){ app.pending_battle = OPP_NONE; app.last_opponent = OPP_TETSU; app.last_result = 0; app.next = SceneId::OVERWORLD; }
void run_binder(){ app.next = SceneId::OVERWORLD; }
}
