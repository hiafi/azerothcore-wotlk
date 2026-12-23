// Host tests for TrashKitsBLogic.h (T2, trash kit B). A stub by WP-S0: the header stands alone. T2 owns it.
#include "../src/MoltenCore/TrashKitsBLogic.h"
#include "check.h"

using namespace McTrashB;

int main()
{
    CHECK(kMapMoltenCore == 409);
    return Report("mcore_trash_b_test");
}
