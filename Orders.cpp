#include "Orders.h"
#include "Map.h"
#include "Player.h"
#include "Cards.h"
#include "PlayerStrategies.h"
#include<random>
#include <algorithm>
#include <stdexcept>
#include <set>
#include <utility>

namespace {
std::set<Player*> conqueredThisTurn;
std::set<std::pair<Player*, Player*>> negotiations;

std::pair<Player*, Player*> negotiationKey(
    Player* a,
    Player* b
) {
    std::less<Player*> less;

    if (less(b, a)) {
        return {b, a};
    }

    return {a, b};
}

// Check an adjacency edge in the Map.h territory graph.
bool adjacentTo(const Territory* source, const Territory* target) {
    if (!source || !target) return false;
    const std::vector<Territory*>& neighbors = source->getAdjacent();
    return std::find(neighbors.begin(), neighbors.end(), target) != neighbors.end();
}
std::string territoryName(const Territory* territory) {
    return territory ? territory->getName() : "null territory";
}
}

Order::Order() : effect(""), executed(false) {}
Order::Order(const Order& other) : Subject(other), effect(other.effect), executed(other.executed) {}
Order& Order::operator=(const Order& other) {
    if (this != &other) { effect = other.effect; executed = other.executed; }
    return *this;
}
Order::~Order() {}
// Negotiation methods
void Order::registerNegotiation(Player* a, Player* b) {
    if (a != nullptr && b != nullptr && a != b) {
        negotiations.insert(negotiationKey(a, b));
    }
}

bool Order::areNegotiating(Player* a, Player* b) {
    if (a == nullptr || b == nullptr) {
        return false;
    }

    return negotiations.count(negotiationKey(a, b)) > 0;
}

void Order::clearNegotiations() {
    negotiations.clear();
}

void Order::recordConquest(Player* player) {
    if (player != nullptr) {
        conqueredThisTurn.insert(player);
    }
}

int Order::awardConquestCards(Deck& deck) {
    int cardsAwarded = 0;

    for (Player* player : conqueredThisTurn) {
        if (player != nullptr &&
            deck.draw(*player->getHand())) {
            ++cardsAwarded;
        }
    }

    // Clear the record for the next turn.
    conqueredThisTurn.clear();

    return cardsAwarded;
}

void Order::clearConquests() {
    conqueredThisTurn.clear();
}


std::string Order::getEffect() const { return effect; }
bool Order::wasExecuted() const { return executed; }
std::ostream& operator<<(std::ostream& out, const Order& order) {
    out << order.getDescription();
    if (order.wasExecuted()) out << " | Effect: " << order.getEffect();
    return out;
}

Deploy::Deploy(Player* p, Territory* t, int n, int* pool)
    : Order(), player(p), target(t), armies(n), reinforcementPool(pool) {}
Deploy::Deploy(const Deploy& other) : Order(other), player(other.player),
    target(other.target), armies(other.armies), reinforcementPool(other.reinforcementPool) {}
Deploy& Deploy::operator=(const Deploy& other) {
    if (this != &other) { Order::operator=(other); player = other.player;
        target = other.target; armies = other.armies; reinforcementPool = other.reinforcementPool; }
    return *this;
}
Deploy::~Deploy() {}
bool Deploy::validate() const {
    return player && target && reinforcementPool && armies > 0 &&
           target->getOwner() == player && *reinforcementPool >= armies;
}

void Deploy::execute() {
    executed = false;
    effect = "Rejected: invalid deploy order";

    if (!validate()) {
        Notify(this);
        return;
    }

    // Deduct armies from the reinforcement pool.
    *reinforcementPool -= armies;

    // Add armies to the target territory.
    target->setArmies(target->getArmies() + armies);

    executed = true;
    effect = "Deployed " + std::to_string(armies)
           + " armies to " + target->getName();
    Notify(this);
}

Order* Deploy::clone() const { return new Deploy(*this); }
std::string Deploy::getDescription() const {
    return "Deploy " + std::to_string(armies) + " armies to " + territoryName(target);
}
std::ostream& operator<<(std::ostream& out, const Deploy& order) {
    return out << static_cast<const Order&>(order);
}

Advance::Advance(Player* p, Territory* s, Territory* t, int n)
    : Order(), player(p), source(s), target(t), armies(n) {}
Advance::Advance(const Advance& other) : Order(other), player(other.player),
    source(other.source), target(other.target), armies(other.armies) {}
Advance& Advance::operator=(const Advance& other) {
    if (this != &other) { Order::operator=(other); player = other.player; source = other.source;
        target = other.target; armies = other.armies; }
    return *this;
}
Advance::~Advance() {}

bool Advance::validate() const {
    if (!player || !source || !target ||
        source == target || armies <= 0) {
        return false;
    }

    if (source->getOwner() != player ||
        source->getArmies() < armies ||
        !adjacentTo(source, target)) {
        return false;
    }

    Player* defender = target->getOwner();

    // Diplomacy prevents attacks in either direction.
    if (defender != nullptr &&
        defender != player &&
        Order::areNegotiating(player, defender)) {
        return false;
    }

    return true;
}


void Advance::execute() {
    executed = false;
    effect = "Rejected: invalid advance order";

    // Validate before execution.
    if (!validate()) {
        Notify(this);
        return;
    }

    // CASE 1: Friendly movement
    if (target->getOwner() == player) {
        source->setArmies(source->getArmies() - armies);
        target->setArmies(target->getArmies() + armies);

        executed = true;
        effect = "Moved " + std::to_string(armies)
               + " armies from " + source->getName()
               + " to " + target->getName();
        Notify(this);
        return;
    }

    // CASE 2: Attack enemy territory
    Player* defender = target->getOwner();

    // A3: An attacked Neutral player becomes Aggressive.
    // This happens on a valid enemy attack, even if it fails.
    if (defender != nullptr &&
        dynamic_cast<NeutralPlayerStrategy *>(
            defender->getStrategy()) != nullptr)
    {
        defender->setStrategy(
            new AggressivePlayerStrategy(defender)
        );
    }

    int attackingArmies = armies;
    int defendingArmies = target->getArmies();

    // Remove attacking armies from source.
    source->setArmies(source->getArmies() - armies);

    // Random battle simulation.
    static std::mt19937 rng(std::random_device{}());

    std::bernoulli_distribution attackerHit(0.60);
    std::bernoulli_distribution defenderHit(0.70);

    int defenderLosses = 0;
    int attackerLosses = 0;

    // Each attacker gets one independent chance.
    for (int i = 0; i < attackingArmies; ++i) {
        if (attackerHit(rng)) {
            ++defenderLosses;
        }
    }

    // Each defender gets one independent chance.
    // Use ORIGINAL army counts for simultaneous battle.
    for (int i = 0; i < defendingArmies; ++i) {
        if (defenderHit(rng)) {
            ++attackerLosses;
        }
    }

    // Casualties cannot exceed available armies.
    defenderLosses = std::min(
        defenderLosses, defendingArmies
    );
    attackerLosses = std::min(
        attackerLosses, attackingArmies
    );

    int survivingAttackers =
        attackingArmies - attackerLosses;

    int survivingDefenders =
        defendingArmies - defenderLosses;

    target->setArmies(survivingDefenders);

    // CASE 2A: Conquest
    if (survivingDefenders == 0 &&
        survivingAttackers > 0) {

        if (defender != nullptr) {
            defender->removeTerritory(target);
        }

        // This also sets the territory owner to player.
        player->addTerritory(target);

        target->setArmies(survivingAttackers);
        Order::recordConquest(player);
        player->setConqueredThisTurn(true);
        effect = "Conquered " + target->getName()
               + " with "
               + std::to_string(survivingAttackers)
               + " surviving armies.";
    }
    else {
        // Implementation choice:
        // surviving attackers retreat to source.
        source->setArmies(
            source->getArmies() + survivingAttackers
        );

        effect = "Attack on " + target->getName()
               + " failed. Attackers survived: "
               + std::to_string(survivingAttackers)
               + ", defenders survived: "
               + std::to_string(survivingDefenders);
    }

    executed = true;
    Notify(this);
}

Order* Advance::clone() const { return new Advance(*this); }
std::string Advance::getDescription() const {
    return "Advance " + std::to_string(armies) + " armies from " + territoryName(source) +
           " to " + territoryName(target);
}
std::ostream& operator<<(std::ostream& out, const Advance& order) {
    return out << static_cast<const Order&>(order);
}

Bomb::Bomb(Player* p, Territory* t, Territory* witness)
    : Order(), player(p), target(t), adjacentOwnedTerritory(witness) {}
Bomb::Bomb(const Bomb& other) : Order(other), player(other.player),
    target(other.target), adjacentOwnedTerritory(other.adjacentOwnedTerritory) {}
Bomb& Bomb::operator=(const Bomb& other) {
    if (this != &other) { Order::operator=(other); player = other.player;
        target = other.target; adjacentOwnedTerritory = other.adjacentOwnedTerritory; }
    return *this;
}
Bomb::~Bomb() {}

bool Bomb::validate() const {
    return player &&
           target &&
           adjacentOwnedTerritory &&
           target->getOwner() &&
           target->getOwner() != player &&
           adjacentOwnedTerritory->getOwner() == player &&
           adjacentTo(adjacentOwnedTerritory, target) &&
           !Order::areNegotiating(player, target->getOwner());
}



void Bomb::execute() {
    executed = false;
    effect = "Rejected: invalid bomb order";

    // Invalid Bomb must not change the defender's strategy.
    if (!validate()) {
        Notify(this);
        return;
    }

    // A3 Fix #04:
    // A valid Bomb against a Neutral player is treated as an attack.
    // The Neutral player becomes Aggressive immediately.
    Player* defender = target->getOwner();

    if (defender != nullptr &&
        dynamic_cast<NeutralPlayerStrategy*>(
            defender->getStrategy()) != nullptr)
    {
        defender->setStrategy(
            new AggressivePlayerStrategy(defender)
        );
    }

    // Apply the original Bomb effect.
    int before = target->getArmies();
    int after = before / 2;

    target->setArmies(after);

    executed = true;
    effect = "Bombed " + target->getName()
           + ": armies reduced from "
           + std::to_string(before)
           + " to " + std::to_string(after);

    Notify(this);
}


Order* Bomb::clone() const { return new Bomb(*this); }
std::string Bomb::getDescription() const { return "Bomb " + territoryName(target); }
std::ostream& operator<<(std::ostream& out, const Bomb& order) {
    return out << static_cast<const Order&>(order);
}

Blockade::Blockade(Player* p, Territory* t) : Order(), player(p), target(t) {}
Blockade::Blockade(const Blockade& other) : Order(other), player(other.player), target(other.target) {}
Blockade& Blockade::operator=(const Blockade& other) {
    if (this != &other) { Order::operator=(other); player = other.player; target = other.target; }
    return *this;
}
Blockade::~Blockade() {}
bool Blockade::validate() const { return player && target && target->getOwner() == player; }

void Blockade::execute() {
    executed = false;
    effect = "Rejected: invalid blockade order";

    if (!validate()) {
        Notify(this);
        return;
    }

    // a3 updates.
   
    static Player neutralPlayer("Neutral");
    static bool neutralInitialized = false;

    if (!neutralInitialized)
    {
        neutralPlayer.setStrategy(
            new NeutralPlayerStrategy(&neutralPlayer)
        );
        neutralInitialized = true;
    }


    Player* previousOwner = target->getOwner();

    // Double armies.
    target->setArmies(target->getArmies() * 2);

    // Remove territory from its previous owner.
    previousOwner->removeTerritory(target);

    // Transfer ownership to Neutral player.
    neutralPlayer.addTerritory(target);

    executed = true;
    effect = "Blockade executed on " + target->getName()
           + ". Armies doubled and ownership "
             "transferred to Neutral player.";
    Notify(this);
}

Order* Blockade::clone() const { return new Blockade(*this); }
std::string Blockade::getDescription() const { return "Blockade " + territoryName(target); }
std::ostream& operator<<(std::ostream& out, const Blockade& order) {
    return out << static_cast<const Order&>(order);
}

Airlift::Airlift(Player* p, Territory* s, Territory* t, int n)
    : Order(), player(p), source(s), target(t), armies(n) {}
Airlift::Airlift(const Airlift& other) : Order(other), player(other.player),
    source(other.source), target(other.target), armies(other.armies) {}
Airlift& Airlift::operator=(const Airlift& other) {
    if (this != &other) { Order::operator=(other); player = other.player;
        source = other.source; target = other.target; armies = other.armies; }
    return *this;
}
Airlift::~Airlift() {}

bool Airlift::validate() const {
    return player && source && target &&
           source != target &&
           armies > 0 &&
           source->getOwner() == player &&
           target->getOwner() == player &&
           source->getArmies() >= armies;
}


void Airlift::execute() {
    executed = false;
    effect = "Rejected: invalid airlift order";

    if (!validate()) {
        Notify(this);
        return;
    }

    // Remove armies from source territory.
    source->setArmies(source->getArmies() - armies);

    // Add armies to target territory.
    target->setArmies(target->getArmies() + armies);

    executed = true;
    effect = "Airlifted " + std::to_string(armies)
           + " armies from " + source->getName()
           + " to " + target->getName();
    Notify(this);
}

Order* Airlift::clone() const { return new Airlift(*this); }
std::string Airlift::getDescription() const {
    return "Airlift " + std::to_string(armies) + " armies from " + territoryName(source) +
           " to " + territoryName(target);
}
std::ostream& operator<<(std::ostream& out, const Airlift& order) {
    return out << static_cast<const Order&>(order);
}

Negotiate::Negotiate(Player* p, Player* t) : Order(), player(p), targetPlayer(t) {}
Negotiate::Negotiate(const Negotiate& other)
    : Order(other), player(other.player), targetPlayer(other.targetPlayer) {}
Negotiate& Negotiate::operator=(const Negotiate& other) {
    if (this != &other) { Order::operator=(other); player = other.player;
        targetPlayer = other.targetPlayer; }
    return *this;
}
Negotiate::~Negotiate() {}
bool Negotiate::validate() const { return player && targetPlayer && player != targetPlayer; }

void Negotiate::execute() {
    executed = false;
    effect = "Rejected: invalid negotiate order";

    if (!validate()) {
        Notify(this);
        return;
    }

    Order::registerNegotiation(player, targetPlayer);
    player->addNegotiatedPlayer(targetPlayer);
    targetPlayer->addNegotiatedPlayer(player);
    executed = true;
    effect = "Negotiation successful. "
             "Both players cannot attack each other "
             "for the remainder of this turn.";
    Notify(this);
}

Order* Negotiate::clone() const { return new Negotiate(*this); }
std::string Negotiate::getDescription() const { return "Negotiate with another player"; }
std::ostream& operator<<(std::ostream& out, const Negotiate& order) {
    return out << static_cast<const Order&>(order);
}

OrdersList::OrdersList() {}
OrdersList::OrdersList(const OrdersList& other) : Subject(other) {
    try {
        orders.reserve(other.orders.size());
        for (Order* order : other.orders) orders.push_back(order->clone());
    } catch (...) {
        for (Order* order : orders) delete order;
        throw;
    }
}
OrdersList& OrdersList::operator=(const OrdersList& other) {
    if (this != &other) {
        OrdersList temp(other);
        orders.swap(temp.orders);
    }
    return *this;
}
OrdersList::~OrdersList() {
    for (Order* order : orders) delete order;
}
void OrdersList::addOrder(Order* order) {
    if (!order) return;
    if (std::find(orders.begin(), orders.end(), order) != orders.end())
        throw std::invalid_argument("The same Order* is already in this list");
    // Take ownership only after successfully adding the pointer.
    orders.push_back(order);
    Notify(this);
}
bool OrdersList::move(int fromIndex, int toIndex) {
    if (fromIndex < 0 || toIndex < 0 || fromIndex >= size() || toIndex >= size()) return false;
    if (fromIndex == toIndex) return true;
    if (fromIndex < toIndex) {
        std::rotate(orders.begin() + fromIndex, orders.begin() + fromIndex + 1,
                    orders.begin() + toIndex + 1);
    } else {
        std::rotate(orders.begin() + toIndex, orders.begin() + fromIndex,
                    orders.begin() + fromIndex + 1);
    }
    return true;
}
bool OrdersList::remove(int index) {
    if (index < 0 || index >= size()) return false;
    delete orders[index];
    orders.erase(orders.begin() + index);
    return true;
}
int OrdersList::size() const { return static_cast<int>(orders.size()); }
Order* OrdersList::getOrder(int index) const {
    return (index < 0 || index >= size()) ? nullptr : orders[index];
}
std::ostream& operator<<(std::ostream& out, const OrdersList& list) {
    out << "OrdersList contains " << list.orders.size() << " orders:\n";
    for (std::size_t i = 0; i < list.orders.size(); ++i)
        out << i << ": " << *list.orders[i] << '\n';
    return out;
}

// Log the order effect.
std::string Order::stringToLog() const {
    return "Order executed: " + getDescription() + " | " + effect;
}
// Log the last order added.
std::string OrdersList::stringToLog() const {
    return orders.empty() ? "OrdersList is empty" : "Order added: " + orders.back()->getDescription();
}
