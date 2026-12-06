// @component testkit
// @purpose   Spolecny main() testu: implementace doctestu prelozena jednou pro vsechny testy.
// @depends   -
//
// Testovaci soubor pak obsahuje jen "#include <doctest.h>" a sve TEST_CASE.
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest.h>
