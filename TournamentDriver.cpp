// Run from the repository root after the team's tournament code is integrated.
#include "CommandProcessing.h"
#include "GameEngine.h"
#include "LoggingObserver.h"
#include <iostream>
#include <sstream>

// Demonstrates one invalid command followed by a valid tournament command.
void testTournament()
{
    std::istringstream input(
        "tournament -M westeros_essos.map -P Human Neutral -G 1 -D 10\n"
        "tournament -M westeros_essos.map "
        "-P Aggressive Benevolent Neutral Cheater -G 2 -D 10\n");
    CommandProcessor commands(input);
    LogObserver logger;
    GameEngine engine;
    engine.Attach(&logger);
    engine.startupPhase(commands, std::cout);

    // Command processing and tournament execution are the teammates' parts.
    if (engine.getState() == GameState::End)
        std::cout << "Tournament completed; see gamelog.txt\n";
    else
        std::cout << "Tournament command processing and execution still need team integration.\n";
}

int main()
{
    testTournament();
    return 0;
}
