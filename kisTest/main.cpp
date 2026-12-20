//
//  main.cpp
//  kisTest
//
//  Created by Sylvain Gibouret on 20/01/2024.
//

#include "UnitCpp/UnitCpp.h"

#include <kisCore/kisMem.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
int main(int argc, const char * argv[])
{
    // kisArray and other kisCore containers allocate through kisMem. Ending the scope asserts that
    // the tests freed everything.
    kisMemInit();
    kisMemThreadInit();
    KIS_MEM_SCOPE_BEGIN(kisMemTag::Core);

    const int result = UnitCpp::TestRegister::test_register().run_tests();

    KIS_MEM_SCOPE_END(kisMemTag::Core);
    kisMemThreadShutdown();
    kisMemShutdown();

    return result;
}
