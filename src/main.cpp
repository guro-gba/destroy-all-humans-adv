// Duel Days '98 - entry point and scene loop.
#include "bn_core.h"
#include "dd_app.h"

int main()
{
    bn::core::init();
    dd::new_game();
#ifdef DD_TEST_SCENE
    dd::app.next = dd::SceneId::DD_TEST_SCENE;
#endif
    while(true)
    {
        switch(dd::app.next)
        {
        case dd::SceneId::TITLE: dd::run_title(); break;
        case dd::SceneId::INTRO: dd::run_intro(); break;
        case dd::SceneId::OVERWORLD: dd::run_overworld(); break;
        case dd::SceneId::BATTLE: dd::run_battle(); break;
        case dd::SceneId::BINDER: dd::run_binder(); break;
        default: dd::app.next = dd::SceneId::TITLE; break;
        }
    }
}
