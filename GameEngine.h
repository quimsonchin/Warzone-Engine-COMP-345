#ifndef GAME_ENGINE_H
#define GAME_ENGINE_H

#include <cstddef>
#include <iostream>
#include <string>
#include <vector>
#include "LoggingObserver.h"

class Map;
class Player;
class Deck;
class CommandProcessor;
class TournamentSettings;

// Exact A2 states ("End" represents quitting the program).
enum class GameState
{
    Start,
    MapLoaded,
    MapValidated,
    PlayersAdded,
    AssignReinforcement,
    IssueOrders,
    ExecuteOrders,
    Win,
    End
};

// A2 game controller.
class GameEngine : public Subject, public ILoggable
{
public:
    GameEngine();
    GameEngine(const GameEngine &other);
    GameEngine &operator=(const GameEngine &other);
    ~GameEngine();

    // Process a STATE EVENT, not the physical game action itself.
    // Kaila's startupPhase() should call this only AFTER a successful action.
    bool transition(const std::string &event);
    GameState getState() const;
    std::string getStateName() const;
    std::vector<std::string> getAvailableCommands() const;
    bool isFinished() const;
    std::string stringToLog() const override;

    // Kaila supplies the map and the list of Player objects after startup.
    // They must outlive the GameEngine and its game loop.
    void setMap(Map *map);
    void setDeck(Deck *deck);
    void setPlayers(const std::vector<Player *> &players);
    const std::vector<Player *> &getActivePlayers() const;

    // A2, Part 3b
    void reinforcementPhase();
    void issueOrdersPhase();
    void executeOrdersPhase();
    void mainGameLoop();
    // A3 Part 2: Run one tournament game and return its winner or Draw.
    std::string playTournamentGame(int maxTurns);
    // A3 Part 2: Execute a complete tournament.
    bool runTournament(const TournamentSettings &settings,
                       std::ostream &output);
    // Write the tournament results through the logger.
    void logTournamentResults(const std::vector<std::string> &maps,
                              const std::vector<std::string> &strategies, int games, int maxTurns,
                              const std::vector<std::vector<std::string>> &results);

    // A2 Part 2: reads loadmap/validatemap/addplayer/gamestart.
    void startupPhase();
    void startupPhase(std::istream &input, std::ostream &output);
    // Shared console/file command source, with validation and command effects.
    void startupPhase(CommandProcessor &commands, std::ostream &output);
    void removeEliminatedPlayers();
    Player *checkWinner() const;
    unsigned int getTurnNumber() const;

    // A3 tournament: sets up one game by itself (loadmap, validatemap, addplayer, gamestart), true if it worked
    bool setupTournamentGame(const std::string &mapFile, const std::vector<std::string> &strategies, std::ostream &output);

    friend std::ostream &operator<<(std::ostream &out, const GameEngine &engine);

private:
    std::string *tournamentReport; // Saved tournament results (owned)
    GameState currentState;
    Map *map;                             // borrowed, do not delete
    Deck *deck;                           // borrowed, do not delete
    std::vector<Player *> *activePlayers; // owned vector; borrowed elements
    unsigned int turnNumber;

    // The engine borrows objects supplied with setMap/setDeck/setPlayers.
    // It owns only the objects it creates during startupPhase().
    Map *ownedMap;
    Deck *ownedDeck;
    std::vector<Player *> *ownedPlayers;

    void releaseStartupResources();
    void resetForNewGame(); // wipes the last game so a new one can start clean
    std::string handleStartupCommand(const std::string &line);
    std::string loadMapCommand(const std::string &fileName);
    std::string validateMapCommand();
    std::string addPlayerCommand(const std::string &playerName);
    std::string gameStartCommand();
    void listMapFiles(std::ostream &output) const;

    int countOwnedTerritories(const Player *player) const;
    int continentBonus(const Player *player) const;
    bool executeNextOrder(Player *player, bool deployOnly);
};

#endif
