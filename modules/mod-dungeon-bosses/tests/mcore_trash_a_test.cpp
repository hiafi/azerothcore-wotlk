// Host tests for TrashKitsALogic.h (T1, trash kit A). A stub by WP-S0: the header stands alone. T1 owns it.
#include "../src/MoltenCore/TrashKitsALogic.h"
#include "check.h"

using namespace McTrashA;

int main()
{
    CHECK(kMapMoltenCore == 409);
    return Report("mcore_trash_a_test");
}
