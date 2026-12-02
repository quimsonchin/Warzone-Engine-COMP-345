// Run from the repository root. An optional argument supplies a command file.
#include "CommandProcessing.h"
#include "GameEngine.h"
#include "LoggingObserver.h"
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>

void testTournament(int argc, char *argv[])
{
    // First command demonstrates rejection; the second plays two games on the valid map.
    std::istringstream sample(
        "tournament -M two_continents.map -P Human Neutral -G 1 -D 10\n"
        "tournament -M westeros_essos.map "
        "-P Aggressive Benevolent Neutral Cheater -G 2 -D 10\n");
    std::unique_ptr<CommandProcessor> commands;
    if (argc == 2)
    {
        auto file = std::make_unique<FileCommandProcessorAdapter>(argv[1]);
        if (!file->isOpen())
            throw std::runtime_error("Cannot open tournament command file");
        commands = std::move(file);
    }
    else
        commands = std::make_unique<CommandProcessor>(sample);

    GameEngine engine;
    LogObserver logger;
    engine.Attach(&logger);
    engine.startupPhase(*commands, std::cout);
    // Command validation and tournament execution are implemented by teammates.
    // Once integrated, startupPhase runs the tournament and logs its actual results.
    if (engine.getState() == GameState::End)
        std::cout << "Tournament completed; see gamelog.txt\n";
    else
        std::cout << "Tournament command processing and execution still need team integration.\n";
}

int main(int argc, char *argv[])
{
    try
    {
        testTournament(argc, argv);
    }
    catch (const std::exception &error)
    {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return 0;
}
