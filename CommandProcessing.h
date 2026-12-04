#pragma once

#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "GameEngine.h"
#include "LoggingObserver.h"

// A command typed by the user or read from a file, plus its effect.
class Command : public Subject, public ILoggable {
public:
  // Format the log entry.
  std::string stringToLog() const override;
  // Effect starts empty until the command runs.
  Command(const std::string &command);

  // Copies the text and effect.
  Command(const Command &other);

  // Copies the text and effect.
  Command &operator=(const Command &other);

  // Nothing to free.
  ~Command();

  // Record what happened when the command ran (or why it was rejected).
  void saveEffect(const std::string &effect);

  // Whole command, e.g. "loadmap westeros_essos.map".
  std::string getCommand() const;

  // First word, e.g. "loadmap".
  std::string getName() const;

  // Rest of the line after the first word, or "" if there isn't one.
  std::string getArgument() const;

  // "" until saveEffect() is called.
  std::string getEffect() const;

  // Prints the command and its effect.
  friend std::ostream &operator<<(std::ostream &out, const Command &command);

private:
  std::string command;
  std::string effect;
};

// What a tournament command asks for (A3 Part 2):
//   tournament -M <listofmapfiles> -P <listofplayerstrategies>
//              -G <numberofgames> -D <maxnumberofturns>
// Lists can be separated by spaces, commas or both, for example:
//   tournament -M a.map, b.map -P Aggressive Cheater -G 2 -D 20
// The options can come in any order, but each one must be given exactly once.
class TournamentSettings {
public:
  // Starts empty, with 0 games and 0 turns, until parse() succeeds.
  TournamentSettings();

  // Copies the maps, strategies, games and turns.
  TournamentSettings(const TournamentSettings &other);

  // Copies the maps, strategies, games and turns.
  TournamentSettings &operator=(const TournamentSettings &other);

  // Nothing to free.
  ~TournamentSettings();

  // Reads everything after the word "tournament". Checks the limits:
  // 1 to 5 different maps, 2 to 4 different computer strategies, 1 to 5
  // games and 10 to 50 turns. Strategy names don't care about case and are
  // stored as "Aggressive", "Benevolent", "Neutral" or "Cheater".
  // Returns true and fills these settings if the arguments are valid.
  // Otherwise returns false, puts the reason in error and changes nothing.
  // Map files are only checked later, when the GameEngine loads them.
  bool parse(const std::string &arguments, std::string &error);

  // Map file names from -M, in the order they were given.
  const std::vector<std::string> &getMaps() const;

  // Strategy names from -P, for example Aggressive and Cheater.
  const std::vector<std::string> &getStrategies() const;

  // Games to play on each map (-G).
  int getNumberOfGames() const;

  // Turns before a game is called a draw (-D).
  int getMaxTurns() const;

  // Prints the settings like the top of the tournament report:
  //   Tournament mode:
  //   M: a.map, b.map
  //   P: Aggressive, Cheater
  //   G: 2
  //   D: 20
  friend std::ostream &operator<<(std::ostream &out,
                                  const TournamentSettings &settings);

private:
  std::vector<std::string> maps;
  std::vector<std::string> strategies;
  int numberOfGames;
  int maxTurns;
};

// Reads commands from the console and keeps every one it reads.
// The GameEngine and Player get their commands through getCommand().
class CommandProcessor : public Subject, public ILoggable {
public:
  // Format the log entry.
  std::string stringToLog() const override;
  // Starts with no commands, reading from the console.
  CommandProcessor();

  // Reads commands from an existing stream, e.g. an injected test input.
  // The caller must keep that stream alive while commands are being read.
  explicit CommandProcessor(std::istream &source);

  // Deep copies the saved commands.
  CommandProcessor(const CommandProcessor &other);

  // Deep copies the saved commands.
  CommandProcessor &operator=(const CommandProcessor &other);

  // Deletes the saved commands.
  virtual ~CommandProcessor();

  // Reads and saves the next command. Returns nullptr once input runs out.
  // The processor still owns the returned command.
  Command *getCommand();

  // Is this command allowed in this state? If not, the reason is saved as
  // the command's effect. A tournament command is only allowed in the start
  // state, and its arguments must also pass TournamentSettings::parse().
  bool validate(Command *command, GameState state);

  // Every command read so far, valid or not.
  const std::vector<Command *> &getCommands() const;

  // Prints every saved command with its effect.
  friend std::ostream &operator<<(std::ostream &out,
                                  const CommandProcessor &processor);

protected:
  // Next non-blank line from the console, or "" when input is closed.
  virtual std::string readCommand();

  // Adds the command to the list.
  Command *saveCommand(const std::string &commandText);

private:
  // Deletes every command and empties the list.
  void clearCommands();

  // Appends a deep copy of each command in source.
  void copyCommands(const std::vector<Command *> &source);

  std::vector<Command *> commands; // owned
  std::istream *input;              // borrowed; std::cin by default
};

// Reads a text file line by line.
class FileLineReader {
public:
  // Opens the file at the start.
  FileLineReader(const std::string &fileName);

  // Streams can't be copied, so this opens the same file from the start.
  FileLineReader(const FileLineReader &other);

  // Opens the other reader's file from the start.
  FileLineReader &operator=(const FileLineReader &other);

  // Closes the file.
  ~FileLineReader();

  // Next non-blank line, or "" at end of file.
  std::string readLineFromFile();

  // False if the file couldn't be opened.
  bool isOpen() const;

  // Prints the file name and whether it's open.
  friend std::ostream &operator<<(std::ostream &out,
                                  const FileLineReader &reader);

private:
  std::string fileName;
  std::ifstream *file; // owned
};

// Adapter: same interface as CommandProcessor, but the commands come from
// a saved text file instead of the console.
class FileCommandProcessorAdapter : public CommandProcessor {
public:
  // Reads commands from fileName.
  FileCommandProcessorAdapter(const std::string &fileName);

  // Copies the saved commands and opens the file from the start.
  FileCommandProcessorAdapter(const FileCommandProcessorAdapter &other);

  // Copies the saved commands and reopens the file from the start.
  FileCommandProcessorAdapter &
  operator=(const FileCommandProcessorAdapter &other);

  // Deletes the file reader.
  ~FileCommandProcessorAdapter() override;

  // False if the command file couldn't be opened.
  bool isOpen() const;

  // Prints the file being read, then the saved commands.
  friend std::ostream &operator<<(std::ostream &out,
                                  const FileCommandProcessorAdapter &adapter);

protected:
  // Reads from the file instead of the console.
  std::string readCommand() override;

private:
  FileLineReader *flr; // owned
};
