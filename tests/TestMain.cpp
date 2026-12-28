// Test di BESSEL. Si eseguono con: build/BesselTests_artefacts/Release/BesselTests
// I suoni da ascoltare finiscono in test-wav/

#include "TestCheck.h"

void runEngineTests();
void runPluginTests();

int main()
{
    std::cout << std::unitbuf; // ogni riga esce subito: se qualcosa si ferma, si vede dove
    runEngineTests();
    runPluginTests();

    std::cout << (testFailures() == 0 ? "\nTutti i test sono passati.\n" : "\nAlcuni test sono falliti.\n");
    return testFailures() == 0 ? 0 : 1;
}
