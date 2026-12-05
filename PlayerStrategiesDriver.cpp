// A3 Part 1 driver. Shows the Strategy pattern used by Player in three demos.
// Demo 1: players with different strategies behave differently.
// Demo 2: a player's strategy changes while the game is being played.
// Demo 3: the human player is asked what to do, computer players decide alone.
#include "Cards.h"
#include "GameEngine.h"
#include "Map.h"
#include "Orders.h"
#include "Player.h"
#include "PlayerStrategies.h"

#include <iostream>
#include <string>
#include <vector>

// Prints a demo title so each part is easy to find in the output.
void printTitle(const std::string &title)
{
    std::cout << "\n\n" << title << "\n";
}

/* Builds the small map every demo is played on. The Map owns the territories.
   Winterfell, The Twins, Riverrun and King's Landing are connected in a line.
   The Eyrie is next to The Twins, and Highgarden is next to Riverrun. */
Map *buildDemoMap()
{
    Map *map = new Map();
    Continent *westeros = map->addContinent("Westeros", 5);
    Territory *winterfell = map->addTerritory("Winterfell");
    Territory *twins = map->addTerritory("The Twins");
    Territory *riverrun = map->addTerritory("Riverrun");
    Territory *kingsLanding = map->addTerritory("King's Landing");
    Territory *eyrie = map->addTerritory("The Eyrie");
    Territory *highgarden = map->addTerritory("Highgarden");
    for (Territory *territory : map->getTerritories())
    {
        map->assignToContinent(territory, westeros);
    }
    map->addEdge(winterfell, twins);
    map->addEdge(twins, riverrun);
    map->addEdge(riverrun, kingsLanding);
    map->addEdge(twins, eyrie);
    map->addEdge(riverrun, highgarden);
    return map;
}

// Gives a territory to a player with some armies on it.
void give(Map *map, const std::string &name, Player *owner, int armies)
{
    Territory *territory = map->findTerritory(name);
    owner->addTerritory(territory);
    territory->setArmies(armies);
}

/* Same starting position for every demo: the first player holds the north
   (a weak Winterfell and a strong Twins), the second player holds the rest. */
void dealTerritories(Map *map, Player *first, Player *second)
{
    give(map, "Winterfell", first, 2);
    give(map, "The Twins", first, 8);
    give(map, "Riverrun", second, 4);
    give(map, "King's Landing", second, 5);
    give(map, "The Eyrie", second, 1);
    give(map, "Highgarden", second, 3);
}

// Prints every territory with its owner and armies.
void printMap(const Map *map)
{
    for (const Territory *territory : map->getTerritories())
    {
        std::cout << "  " << territory->getName() << ": "
                  << (territory->getOwner() ? territory->getOwner()->getName() : "nobody")
                  << ", " << territory->getArmies() << " armies\n";
    }
}

// Prints a list of territories on one line, then deletes the list because the caller gave it to us.
void printAndDeleteList(const std::string &title, std::vector<Territory *> *list)
{
    std::cout << "  " << title << ":";
    if (list->empty())
    {
        std::cout << " none";
    }
    for (std::size_t i = 0; i < list->size(); ++i)
    {
        std::cout << (i == 0 ? " " : ", ") << (*list)[i]->getName() << " ("
                  << (*list)[i]->getArmies() << " armies)";
    }
    std::cout << "\n";
    delete list;
}

/* Starts a new turn for the player with some armies to deploy, then calls issueOrder()
   until the player says it is done, printing each order it issues. */
void playIssuingPhase(Player *player, Deck *deck, int reinforcements)
{
    *player->getReinforcementsPool() = reinforcements;
    player->resetTurnState();
    std::cout << "\n"
              << player->getName() << " (" << *player->getStrategy() << ") has "
              << reinforcements << " armies to deploy\n";

    int before = player->getOrdersList()->size();
    int calls = 0;
    while (player->issueOrder(deck))
    {
        ++calls;
        int now = player->getOrdersList()->size();
        if (now > before)
        {
            std::cout << "  issued: " << *player->getOrdersList()->getOrder(now - 1) << "\n";
        }
        before = now;
    }
    std::cout << "  " << player->getName() << " is done for this turn. Orders in its list: "
              << player->getOrdersList()->size() << ", times issueOrder() did something: "
              << calls << "\n";
}

/* Demo 1: the same Player class and the same starting position, but a different
   PlayerStrategy object each time, gives a different behavior. */
void demoDifferentStrategies()
{
    printTitle("Demo 1: different strategies lead to different behavior");

    // Each strategy is tried on a fresh copy of the same game
    const std::vector<std::string> strategyNames = {"Aggressive", "Benevolent", "Neutral", "Cheater"};
    for (const std::string &strategyName : strategyNames)
    {
        Map *map = buildDemoMap();
        Deck *deck = new Deck();
        Player *hero = new Player("Hero");
        Player *enemy = new Player("Enemy");
        dealTerritories(map, hero, enemy);

        PlayerStrategy *strategy = nullptr;
        if (strategyName == "Aggressive")
            strategy = new AggressivePlayerStrategy();
        else if (strategyName == "Benevolent")
            strategy = new BenevolentPlayerStrategy();
        else if (strategyName == "Neutral")
            strategy = new NeutralPlayerStrategy();
        else
            strategy = new CheaterPlayerStrategy();
        hero->setStrategy(strategy); // Player takes ownership and links the strategy to itself

        std::cout << "\nHero uses the " << strategyName << " strategy\n";
        printAndDeleteList("toDefend()", hero->toDefend());
        printAndDeleteList("toAttack()", hero->toAttack());
        playIssuingPhase(hero, deck, 6);
        std::cout << "Map after Hero's issuing phase:\n";
        printMap(map);

        // the cheater's conquest gets recorded for a card, clear it since these players get deleted
        Order::clearConquests();
        delete hero;
        delete enemy;
        delete deck;
        delete map;
    }
}

// Prints the strategy every player is using right now.
void printStrategies(const std::vector<Player *> &players)
{
    std::cout << "Strategies now:";
    for (const Player *player : players)
    {
        std::cout << "  " << player->getName() << " = " << *player->getStrategy();
    }
    std::cout << "\n";
}

// Plays one full turn with the real game engine phases.
void playTurn(GameEngine &engine)
{
    engine.reinforcementPhase();
    engine.issueOrdersPhase();
    engine.executeOrdersPhase();
}

/* Demo 2: the strategy of a player changes during a real game, both by itself
   (an attacked Neutral becomes Aggressive) and by calling setStrategy(). */
void demoStrategyChangesDuringPlay()
{
    printTitle("Demo 2: strategies change dynamically during play");

    Map *map = buildDemoMap();
    Deck *deck = new Deck();
    Player *alice = new Player("Alice");
    Player *bob = new Player("Bob");
    dealTerritories(map, alice, bob);
    alice->setStrategy(new AggressivePlayerStrategy());
    bob->setStrategy(new NeutralPlayerStrategy());
    std::vector<Player *> players = {alice, bob};

    // The engine borrows the map, deck and players, so they are deleted at the end
    GameEngine *engine = new GameEngine();
    engine->setMap(map);
    engine->setDeck(deck);
    engine->setPlayers(players);
    engine->transition("loadmap");
    engine->transition("validatemap");
    engine->transition("addplayer");
    engine->transition("gamestart");

    std::cout << "Start of the game:\n";
    printMap(map);
    printStrategies(players);

    std::cout << "\nTurn 1: Aggressive Alice attacks Neutral Bob\n";
    playTurn(*engine);
    printStrategies(players);
    std::cout << "Bob was attacked, so he is now " << *bob->getStrategy()
              << " (changed by the Advance order, not by the driver)\n";

    std::cout << "\nThe driver now switches Alice to Cheater with setStrategy()\n";
    alice->setStrategy(new CheaterPlayerStrategy());
    printStrategies(players);

    // Play on until someone wins, at most a few turns so the demo stays short
    const int maxTurns = 5;
    for (int turn = 2; turn <= maxTurns && engine->getState() != GameState::Win; ++turn)
    {
        std::cout << "\nTurn " << turn << "\n";
        playTurn(*engine);
        printMap(map);
        printStrategies(players);
    }
    if (engine->getState() == GameState::Win)
    {
        std::cout << "\nWinner: " << engine->checkWinner()->getName() << " ("
                  << *engine->checkWinner()->getStrategy() << ")\n";
    }

    delete engine;
    delete alice;
    delete bob;
    delete deck;
    delete map;
}

/* Demo 3: both players go through the same Player::issueOrder() call. The human
   strategy asks the user on the console, the aggressive one decides by itself. */
void demoHumanAndComputer()
{
    printTitle("Demo 3: the human player asks the user, the computer player decides alone");

    Map *map = buildDemoMap();
    Deck *deck = new Deck();
    Player *human = new Player("You");
    Player *computer = new Player("Computer");
    dealTerritories(map, human, computer);
    human->setStrategy(new HumanPlayerStrategy());
    computer->setStrategy(new AggressivePlayerStrategy());
    deck->draw(*human->getHand()); // one card, so the human can also try playing a card

    std::cout << "Map:\n";
    printMap(map);

    std::cout << "\nThe computer player issues its orders without asking anything:";
    playIssuingPhase(computer, deck, 5);

    std::cout << "\nNow it is your turn. Answer the questions below. "
                 "You can press Ctrl+D to end your turn early.";
    playIssuingPhase(human, deck, 5);

    std::cout << "\nYour orders:\n"
              << *human->getOrdersList() << "\n"
              << "Computer's orders:\n"
              << *computer->getOrdersList() << "\n";

    delete human;
    delete computer;
    delete deck;
    delete map;
}

// Runs the three Part 1 demos in order. The human demo is last because it waits for input.
void testPlayerStrategies()
{
    demoDifferentStrategies();
    demoStrategyChangesDuringPlay();
    demoHumanAndComputer();
}

int main()
{
    testPlayerStrategies();
    return 0;
}
