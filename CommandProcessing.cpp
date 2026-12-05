#include "CommandProcessing.h"

#include <algorithm>
#include <cctype>
#include <sstream>

// State names as they appear in the handout's command table.
static std::string stateLabel(GameState state) {
  switch (state) {
  case GameState::Start:
    return "start";
  case GameState::MapLoaded:
    return "maploaded";
  case GameState::MapValidated:
    return "mapvalidated";
  case GameState::PlayersAdded:
    return "playersadded";
  case GameState::AssignReinforcement:
    return "assignreinforcement";
  case GameState::IssueOrders:
    return "issueorders";
  case GameState::ExecuteOrders:
    return "executeorders";
  case GameState::Win:
    return "win";
  case GameState::End:
    return "end";
  }
  return "unknown";
}

// Strips surrounding whitespace, including the \r from Windows line endings.
static std::string trim(const std::string &text) {
  const std::string whitespace = " \t\r\n";
  const std::size_t first = text.find_first_not_of(whitespace);
  if (first == std::string::npos)
    return "";
  const std::size_t last = text.find_last_not_of(whitespace);
  return text.substr(first, last - first + 1);
}

// What to tell the user when a command that needs an argument has none.
static std::string missingArgumentHint(const std::string &name) {
  if (name == "loadmap")
    return "a map file";
  if (name == "addplayer")
    return "a player name";
  if (name == "tournament")
    return "-M <maps> -P <strategies> -G <games> -D <max turns>";
  return "an argument";
}

// Limits of the tournament command, from the A3 handout.
static const int MIN_TOURNAMENT_MAPS = 1;
static const int MAX_TOURNAMENT_MAPS = 5;
static const int MIN_TOURNAMENT_STRATEGIES = 2;
static const int MAX_TOURNAMENT_STRATEGIES = 4;
static const int MIN_TOURNAMENT_GAMES = 1;
static const int MAX_TOURNAMENT_GAMES = 5;
static const int MIN_TOURNAMENT_TURNS = 10;
static const int MAX_TOURNAMENT_TURNS = 50;

// Lowercase copy of text, used to compare names without caring about case.
static std::string toLower(const std::string &text) {
  std::string lower = text;
  for (char &c : lower) {
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }
  return lower;
}

// Splits a word on commas and adds each non-empty piece to values, so both
// "a.map,b.map" and "a.map," work.
static void addListValues(const std::string &word,
                          std::vector<std::string> &values) {
  std::string piece;
  std::istringstream pieces(word);
  while (std::getline(pieces, piece, ',')) {
    piece = trim(piece);
    if (!piece.empty()) {
      values.push_back(piece);
    }
  }
}

// True if the same value appears twice. Strategy names are compared after
// they have been turned into their proper names, so case doesn't matter there.
static bool hasDuplicate(const std::vector<std::string> &values,
                         std::string &duplicate) {
  for (std::size_t i = 0; i < values.size(); ++i) {
    if (std::find(values.begin() + i + 1, values.end(), values[i]) !=
        values.end()) {
      duplicate = values[i];
      return true;
    }
  }
  return false;
}

// Checks that a list has between low and high items, all different.
static bool checkListSize(const std::string &option, const std::string &what,
                          const std::vector<std::string> &values, int low,
                          int high, std::string &error) {
  const int count = static_cast<int>(values.size());
  if (count < low || count > high) {
    error = option + " needs " + std::to_string(low) + " to " +
            std::to_string(high) + " " + what + ", got " +
            std::to_string(count);
    return false;
  }
  std::string duplicate;
  if (hasDuplicate(values, duplicate)) {
    error = option + " lists \"" + duplicate + "\" twice";
    return false;
  }
  return true;
}

// Reads the single whole number given to -G or -D and checks its range.
static bool readTournamentNumber(const std::string &option,
                                 const std::vector<std::string> &values,
                                 int low, int high, int &number,
                                 std::string &error) {
  const std::string range =
      std::to_string(low) + " to " + std::to_string(high);
  if (values.size() != 1) {
    error = option + " needs one number from " + range;
    return false;
  }
  const std::string &text = values[0];
  const bool allDigits =
      !text.empty() && std::all_of(text.begin(), text.end(), [](char c) {
        return std::isdigit(static_cast<unsigned char>(c)) != 0;
      });
  if (!allDigits) {
    error = option + " needs a whole number, got \"" + text + "\"";
    return false;
  }
  // Very long numbers are out of range anyway, and would overflow stoi.
  number = text.size() > 9 ? high + 1 : std::stoi(text);
  if (number < low || number > high) {
    error = option + " must be from " + range + ", got " + text;
    return false;
  }
  return true;
}

// Turns a strategy name typed by the user into its proper name, for example
// "cheater" becomes "Cheater". Returns "" if it isn't a computer strategy.
static std::string computerStrategyName(const std::string &typed) {
  const std::vector<std::string> known = {"Aggressive", "Benevolent",
                                          "Neutral", "Cheater"};
  for (const std::string &name : known) {
    if (toLower(typed) == toLower(name)) {
      return name;
    }
  }
  return "";
}

// ---------------------------------------------------------------- Command

Command::Command(const std::string &command)
    : command(trim(command)), effect("") {}

Command::Command(const Command &other)
    : Subject(other), command(other.command), effect(other.effect) {}

Command &Command::operator=(const Command &other) {
  if (this != &other) {
    command = other.command;
    effect = other.effect;
  }
  return *this;
}

Command::~Command() {}

void Command::saveEffect(const std::string &effect) {
  this->effect = effect;
  Notify(this);
}

// Log the command effect.
std::string Command::stringToLog() const {
  return "Command effect: " + command + " -> " + effect;
}

std::string Command::getCommand() const { return command; }

std::string Command::getName() const {
  std::istringstream words(command);
  std::string name;
  words >> name;
  return name;
}

// Takes the whole rest of the line, so names with spaces still work.
std::string Command::getArgument() const {
  const std::size_t space = command.find_first_of(" \t");
  if (space == std::string::npos)
    return "";
  return trim(command.substr(space));
}

std::string Command::getEffect() const { return effect; }

// Prints: loadmap x.map: effect
std::ostream &operator<<(std::ostream &out, const Command &command) {
  out << command.command << ": "
      << (command.effect.empty() ? "(not run yet)" : command.effect);
  return out;
}

// ----------------------------------------------------- TournamentSettings

TournamentSettings::TournamentSettings()
    : maps(), strategies(), numberOfGames(0), maxTurns(0) {}

TournamentSettings::TournamentSettings(const TournamentSettings &other)
    : maps(other.maps), strategies(other.strategies),
      numberOfGames(other.numberOfGames), maxTurns(other.maxTurns) {}

TournamentSettings &
TournamentSettings::operator=(const TournamentSettings &other) {
  if (this != &other) {
    maps = other.maps;
    strategies = other.strategies;
    numberOfGames = other.numberOfGames;
    maxTurns = other.maxTurns;
  }
  return *this;
}

TournamentSettings::~TournamentSettings() {}

// First groups the words under the option before them (-M, -P, -G or -D),
// then checks each group. Nothing is changed unless everything is valid.
bool TournamentSettings::parse(const std::string &arguments,
                               std::string &error) {
  const std::vector<std::string> options = {"-M", "-P", "-G", "-D"};
  std::vector<std::vector<std::string>> values(options.size());
  std::vector<bool> seen(options.size(), false);
  int current = -1; // index of the option being read, -1 before the first

  std::istringstream words(arguments);
  std::string word;
  while (words >> word) {
    if (word[0] == '-') {
      // -m works the same as -M
      std::string flag = word;
      for (char &c : flag) {
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
      }
      const auto found = std::find(options.begin(), options.end(), flag);
      if (found == options.end()) {
        error = "unknown option \"" + word + "\" (use -M, -P, -G and -D)";
        return false;
      }
      current = static_cast<int>(found - options.begin());
      if (seen[current]) {
        error = options[current] + " is given twice";
        return false;
      }
      seen[current] = true;
    } else if (current < 0) {
      error = "\"" + word + "\" must come after -M, -P, -G or -D";
      return false;
    } else {
      addListValues(word, values[current]);
    }
  }

  for (std::size_t i = 0; i < options.size(); ++i) {
    if (!seen[i]) {
      error = options[i] + " is missing";
      return false;
    }
  }

  const std::vector<std::string> &newMaps = values[0];
  if (!checkListSize("-M", "map files", newMaps, MIN_TOURNAMENT_MAPS,
                     MAX_TOURNAMENT_MAPS, error)) {
    return false;
  }

  std::vector<std::string> newStrategies;
  for (const std::string &typed : values[1]) {
    const std::string name = computerStrategyName(typed);
    if (name.empty()) {
      error = "\"" + typed +
              "\" isn't a computer strategy (use Aggressive, Benevolent, "
              "Neutral or Cheater)";
      return false;
    }
    newStrategies.push_back(name);
  }
  if (!checkListSize("-P", "strategies", newStrategies,
                     MIN_TOURNAMENT_STRATEGIES, MAX_TOURNAMENT_STRATEGIES,
                     error)) {
    return false;
  }

  int newGames = 0;
  int newTurns = 0;
  if (!readTournamentNumber("-G", values[2], MIN_TOURNAMENT_GAMES,
                            MAX_TOURNAMENT_GAMES, newGames, error) ||
      !readTournamentNumber("-D", values[3], MIN_TOURNAMENT_TURNS,
                            MAX_TOURNAMENT_TURNS, newTurns, error)) {
    return false;
  }

  maps = newMaps;
  strategies = newStrategies;
  numberOfGames = newGames;
  maxTurns = newTurns;
  return true;
}

const std::vector<std::string> &TournamentSettings::getMaps() const {
  return maps;
}

const std::vector<std::string> &TournamentSettings::getStrategies() const {
  return strategies;
}

int TournamentSettings::getNumberOfGames() const { return numberOfGames; }

int TournamentSettings::getMaxTurns() const { return maxTurns; }

// Joins a list as "a, b, c".
static std::string joinList(const std::vector<std::string> &values) {
  std::string joined;
  for (std::size_t i = 0; i < values.size(); ++i) {
    joined += (i == 0 ? "" : ", ") + values[i];
  }
  return joined;
}

// Same header as the tournament report in the handout.
std::ostream &operator<<(std::ostream &out,
                         const TournamentSettings &settings) {
  out << "Tournament mode:\n"
      << "M: " << joinList(settings.maps) << '\n'
      << "P: " << joinList(settings.strategies) << '\n'
      << "G: " << settings.numberOfGames << '\n'
      << "D: " << settings.maxTurns;
  return out;
}

// ------------------------------------------------------- CommandProcessor

CommandProcessor::CommandProcessor() : commands(), input(&std::cin) {}

CommandProcessor::CommandProcessor(std::istream &source)
    : commands(), input(&source) {}

CommandProcessor::CommandProcessor(const CommandProcessor &other)
    : Subject(other), commands(), input(other.input) {
  copyCommands(other.commands);
}

CommandProcessor &CommandProcessor::operator=(const CommandProcessor &other) {
  if (this != &other) {
    clearCommands();
    copyCommands(other.commands);
    input = other.input;
  }
  return *this;
}

CommandProcessor::~CommandProcessor() { clearCommands(); }

Command *CommandProcessor::getCommand() {
  const std::string commandText = readCommand();
  if (commandText.empty()) {
    return nullptr;
  }
  return saveCommand(commandText);
}

// Command table from the handout:
//   loadmap <mapfile>      start, maploaded
//   validatemap            maploaded
//   addplayer <playername> mapvalidated, playersadded
//   gamestart              playersadded
//   replay                 win
//   quit                   win
bool CommandProcessor::validate(Command *command, GameState state) {
  if (command == nullptr) {
    return false;
  }

  const std::string name = command->getName();
  const bool hasArgument = !command->getArgument().empty();
  bool validState = false;
  bool needsArgument = false;

  if (name == "loadmap") {
    validState = state == GameState::Start || state == GameState::MapLoaded;
    needsArgument = true;
  } else if (name == "validatemap") {
    validState = state == GameState::MapLoaded;
  } else if (name == "addplayer") {
    validState =
        state == GameState::MapValidated || state == GameState::PlayersAdded;
    needsArgument = true;
  } else if (name == "gamestart") {
    validState = state == GameState::PlayersAdded;
  } else if (name == "replay" || name == "quit") {
    validState = state == GameState::Win;
  } else if (name == "tournament") {
    validState = state == GameState::Start;
    needsArgument = true;
  } else {
    command->saveEffect("\"" + name + "\" isn't a command");
    return false;
  }

  if (!validState) {
    command->saveEffect("Can't " + name + " in " + stateLabel(state));
    return false;
  }
  if (needsArgument && !hasArgument) {
    command->saveEffect(name + " needs " + missingArgumentHint(name));
    return false;
  }
  if (!needsArgument && hasArgument) {
    command->saveEffect(name + " doesn't take an argument");
    return false;
  }
  if (name == "tournament") {
    TournamentSettings settings;
    std::string error;
    if (!settings.parse(command->getArgument(), error)) {
      command->saveEffect("Invalid tournament: " + error);
      return false;
    }
  }
  return true;
}

const std::vector<Command *> &CommandProcessor::getCommands() const {
  return commands;
}

// One saved command per line.
std::ostream &operator<<(std::ostream &out, const CommandProcessor &processor) {
  out << "Saved commands (" << processor.commands.size() << "):";
  for (std::size_t i = 0; i < processor.commands.size(); ++i) {
    out << "\n  " << (i + 1) << ". " << *processor.commands[i];
  }
  return out;
}

// Skips blank lines so hitting Enter doesn't make an empty command.
std::string CommandProcessor::readCommand() {
  std::string line;
  while (std::getline(*input, line)) {
    line = trim(line);
    if (!line.empty()) {
      return line;
    }
  }
  return "";
}

// Invalid commands are kept too, so their effect can be shown later.
Command *CommandProcessor::saveCommand(const std::string &commandText) {
  Command *command = new Command(commandText);
  try {
    commands.push_back(command);
  } catch (...) {
    delete command;
    throw;
  }
  command->Attach(getObserver());
  Notify(this);
  return command;
}

void CommandProcessor::clearCommands() {
  for (Command *command : commands) {
    delete command;
  }
  commands.clear();
}

void CommandProcessor::copyCommands(const std::vector<Command *> &source) {
  for (const Command *command : source) {
    commands.push_back(new Command(*command));
  }
}

// --------------------------------------------------------- FileLineReader

FileLineReader::FileLineReader(const std::string &fileName)
    : fileName(fileName), file(new std::ifstream(fileName)) {}

FileLineReader::FileLineReader(const FileLineReader &other)
    : fileName(other.fileName), file(new std::ifstream(other.fileName)) {}

FileLineReader &FileLineReader::operator=(const FileLineReader &other) {
  if (this != &other) {
    delete file;
    fileName = other.fileName;
    file = new std::ifstream(fileName);
  }
  return *this;
}

FileLineReader::~FileLineReader() { delete file; }

std::string FileLineReader::readLineFromFile() {
  std::string line;
  while (std::getline(*file, line)) {
    line = trim(line);
    if (!line.empty()) {
      return line;
    }
  }
  return "";
}

bool FileLineReader::isOpen() const { return file->is_open(); }

// Prints: file.txt (open)
std::ostream &operator<<(std::ostream &out, const FileLineReader &reader) {
  out << reader.fileName << (reader.isOpen() ? " (open)" : " (couldn't open)");
  return out;
}

// ---------------------------------------------- FileCommandProcessorAdapter

FileCommandProcessorAdapter::FileCommandProcessorAdapter(
    const std::string &fileName)
    : CommandProcessor(), flr(new FileLineReader(fileName)) {}

FileCommandProcessorAdapter::FileCommandProcessorAdapter(
    const FileCommandProcessorAdapter &other)
    : CommandProcessor(other), flr(new FileLineReader(*other.flr)) {}

FileCommandProcessorAdapter &FileCommandProcessorAdapter::operator=(
    const FileCommandProcessorAdapter &other) {
  if (this != &other) {
    CommandProcessor::operator=(other);
    *flr = *other.flr;
  }
  return *this;
}

// The base destructor takes care of the commands.
FileCommandProcessorAdapter::~FileCommandProcessorAdapter() { delete flr; }

bool FileCommandProcessorAdapter::isOpen() const { return flr->isOpen(); }

// Prints the file being read, then the saved commands.
std::ostream &operator<<(std::ostream &out,
                         const FileCommandProcessorAdapter &adapter) {
  out << "Reading from " << *adapter.flr << '\n'
      << static_cast<const CommandProcessor &>(adapter);
  return out;
}

std::string FileCommandProcessorAdapter::readCommand() {
  return flr->readLineFromFile();
}

// Log the last saved command.
std::string CommandProcessor::stringToLog() const {
  if (commands.empty()) return "No commands";
  return "Command saved: " + commands.back()->getCommand();
}
