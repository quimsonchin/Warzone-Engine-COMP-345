// Tournament driver. Run from the project folder.
#include "CommandProcessing.h"
#include "GameEngine.h"
#include "LoggingObserver.h"
#include <iostream>
#include <sstream>

// Test an invalid command, then a valid tournament command.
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
