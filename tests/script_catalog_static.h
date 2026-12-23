#ifndef OPENGOLD_TESTS_SCRIPT_CATALOG_STATIC_H
#define OPENGOLD_TESTS_SCRIPT_CATALOG_STATIC_H

// What every script names, checked without running it: each command decodes and
// is one the engine runs, each jump lands on a command inside the script, and
// each map, picture, creature, item list and script a literal operand names is
// in the game's own archives. The archives' directories are read here byte by
// byte, not through the engine.

#include "opengold/ecl.h"
#include "opengold/gold_box_game.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace opengold::test
{
using ScriptPrograms = std::map<unsigned, std::shared_ptr<const por::EclProgram>>;

// The record numbers of a game's DAX archives, by archive name less its
// extension: "MON3CHA", "GEO1".
class ArchiveDirectories
{
  public:
    explicit ArchiveDirectories(const std::filesystem::path &folder)
    {
        for (const auto &file : std::filesystem::directory_iterator(folder))
        {
            auto name = file.path().stem().string();
            auto extension = file.path().extension().string();
            for (auto *text : {&name, &extension})
            {
                std::ranges::transform(*text, text->begin(),
                                       [](unsigned char letter)
                                       {
                                           return static_cast<char>(std::toupper(letter));
                                       });
            }
            if (extension == ".DAX")
            {
                records_.emplace(name, read_directory(file.path()));
            }
        }
    }

    // Whether PREFIXdSUFFIX holds the record on any disk d, or for all disks
    // without a digit.
    [[nodiscard]] bool holds(const std::string &prefix, const std::string &suffix,
                             unsigned record) const
    {
        const auto matches = [&](const auto &archive)
        {
            const auto &[name, records] = archive;
            const auto digits = name.size() - std::min(name.size(), prefix.size() + suffix.size());
            return digits <= 1 && name.starts_with(prefix) && name.ends_with(suffix) &&
                   records.contains(record);
        };
        return std::ranges::any_of(records_, matches);
    }

  private:
    std::map<std::string, std::set<unsigned>> records_;

    // A DAX file: the directory's size in two bytes, then nine bytes a
    // record, the first its number.
    static std::set<unsigned> read_directory(const std::filesystem::path &path)
    {
        constexpr std::size_t header = 2, row = 9;
        std::ifstream file(path, std::ios::binary);
        std::array<char, header> size{};
        file.read(size.data(), size.size());
        const auto byte = [](char value)
        {
            return static_cast<std::size_t>(static_cast<unsigned char>(value));
        };
        std::vector<char> directory(byte(size[0]) | byte(size[1]) << 8U);
        file.read(directory.data(), static_cast<std::streamsize>(directory.size()));
        std::set<unsigned> records;
        for (std::size_t at = 0; at + row <= directory.size(); at += row)
        {
            records.insert(static_cast<unsigned>(byte(directory[at])));
        }
        return records;
    }
};

// A number a script names that its game's archives lack: the original's own
// slip, or a developers' test script left on the disk.
struct MissingRecord
{
    GoldBoxGame game{};
    unsigned script{};
    char kind{}; // m map, p picture, s sprite, c creature, i combat icon, t item list, e script.
    unsigned number{};
};

constexpr std::array<MissingRecord, 9> missing_records{{
    {GoldBoxGame::gateway_to_the_savage_frontier, 99, 'e', 0}, // A developers' menu.
    {GoldBoxGame::pools_of_darkness, 1, 's', 36},              // A developers' menu.
    {GoldBoxGame::pools_of_darkness, 54, 'p', 107},
    {GoldBoxGame::champions_of_krynn, 16, 's', 9}, // On the overland map, where no sprite loads.
    {GoldBoxGame::champions_of_krynn, 16, 'p', 9},
    {GoldBoxGame::death_knights_of_krynn, 17, 's', 60}, // Overland too.
    {GoldBoxGame::countdown_to_doomsday, 96, 'i', 45},
    {GoldBoxGame::matrix_cubed, 1, 'e', 52}, // A developers' menu.
    {GoldBoxGame::matrix_cubed, 21, 'p', 64},
}};

class StaticChecks
{
  public:
    StaticChecks(GoldBoxGame game, const std::filesystem::path &folder,
                 const ScriptPrograms &programs)
        : game_(game), archives_(folder), programs_(programs)
    {
    }

    // The faults found, each named on the error stream.
    [[nodiscard]] unsigned run()
    {
        for (const auto &[script, program] : programs_)
        {
            check_script(script, *program);
        }
        for (const auto &row : missing_records)
        {
            if (row.game == game_ && !missing_.contains({row.script, row.kind, row.number}))
            {
                fault(row.script, std::string("no longer names the missing ") + row.kind + " " +
                                      std::to_string(row.number));
            }
        }
        return faults_;
    }

    [[nodiscard]] unsigned references() const noexcept
    {
        return references_;
    }

  private:
    GoldBoxGame game_;
    ArchiveDirectories archives_;
    const ScriptPrograms &programs_;
    std::set<std::tuple<unsigned, char, unsigned>> missing_;
    unsigned faults_{}, references_{};

    void fault(unsigned script, const std::string &what)
    {
        std::cerr << game_title(game_) << ", script " << script << ": " << what << "\n";
        ++faults_;
    }

    void check_script(unsigned script, const por::EclProgram &program)
    {
        const auto walk = por::walk_reachable(program);
        for (const auto &error : walk.errors)
        {
            // Past an ON GOTO without a choice left lies data, not commands.
            if (!error.fallthrough_from)
            {
                fault(script, error.message);
            }
        }
        // An ON GOTO goes on past its targets when the choice is none of them.
        // Few scripts have commands there: what the walk reads may be data.
        std::set<std::uint32_t> past_choices;
        for (const auto &instruction : walk.instructions)
        {
            if (por::ecl_opcode(instruction.opcode, game_).name == "ON GOTO")
            {
                past_choices.insert(instruction.next);
            }
        }
        for (const auto &instruction : walk.instructions)
        {
            const auto &command = por::ecl_opcode(instruction.opcode, game_);
            if (!command.executable)
            {
                fault(script, std::string(command.name) + " does not run");
            }
            if (!past_choices.contains(instruction.address))
            {
                check_targets(script, program, instruction);
                check_data(script, program, instruction);
            }
            check_records(script, instruction);
        }
    }

    void check_targets(unsigned script, const por::EclProgram &program,
                       const por::EclInstruction &instruction)
    {
        const std::string_view name = por::ecl_opcode(instruction.opcode, game_).name;
        const bool jumps = name == "GOTO" || name == "GOSUB";
        const bool chooses = name == "ON GOTO" || name == "ON GOSUB";
        if (!jumps && !chooses)
        {
            return;
        }
        const auto memory = program.memory();
        const auto end = memory.origin + program.raw().size() - memory.record_header_size;
        for (std::size_t n = jumps ? 0 : 2; n < instruction.operands.size(); ++n)
        {
            ++references_;
            const auto target = instruction.operands[n].value;
            if (target < program.body_start() || target >= end)
            {
                fault(script, "a jump leaves the script at " + std::to_string(instruction.address));
            }
        }
    }

    // Text and tables a command names in the script's memory are in its block,
    // not past its end.
    void check_data(unsigned script, const por::EclProgram &program,
                    const por::EclInstruction &instruction)
    {
        const std::string_view name = por::ecl_opcode(instruction.opcode, game_).name;
        if (name == "CALL")
        {
            return; // Names an engine routine.
        }
        const auto memory = program.memory();
        const auto end = memory.origin + program.raw().size() - memory.record_header_size;
        for (const auto &operand : instruction.operands)
        {
            const bool names_place = operand.tag % 2 == 1;
            if (!names_place || operand.value < memory.origin || operand.value >= memory.limit)
            {
                continue;
            }
            ++references_;
            if (operand.value >= end)
            {
                fault(script, "names data past its end at " + std::to_string(instruction.address));
            }
        }
    }

    void check_records(unsigned script, const por::EclInstruction &instruction)
    {
        const std::string_view name = por::ecl_opcode(instruction.opcode, game_).name;
        if (name == "NEW ECL")
        {
            const auto &target = instruction.operands.at(0);
            if (target.tag == 0)
            {
                note(script, 'e', target.value, programs_.contains(target.value));
            }
            return;
        }
        // Dark Queen keeps its records in other libraries, whose loading its
        // own tests check; here only its scripts and jumps are.
        if (game_ == GoldBoxGame::dark_queen_of_krynn)
        {
            return;
        }
        const auto archived = [&](std::size_t operand, char kind,
                                  std::initializer_list<std::pair<std::string, std::string>> names)
        {
            constexpr unsigned none = 255, unchanged = 127, blank = 254;
            const auto &named = instruction.operands.at(operand);
            if (named.tag != 0 || named.value == none || named.value == blank ||
                (kind == 'm' && named.value == unchanged))
            {
                return;
            }
            const auto held = [&](const auto &archive)
            {
                return archives_.holds(archive.first, archive.second, named.value);
            };
            note(script, kind, named.value, std::ranges::any_of(names, held));
        };
        if (name == "LOAD FILES" && instruction.opcode == 0x21)
        {
            archived(0, 'm', {{"GEO", ""}});
        }
        else if (name == "PICTURE")
        {
            archived(0, 'p', {{"PIC", ""}, {"PIC", "A"}, {"BIGPIC", ""}, {"BODY", ""}});
        }
        else if (name == "SETUP MONSTER" || name == "ENCOUNTER MENU")
        {
            archived(0, 's', {{"SPRIT", ""}});
            archived(2, 'p', {{"PIC", ""}, {"PIC", "A"}, {"BIGPIC", ""}, {"BODY", ""}});
        }
        else if (name == "LOAD MONSTER")
        {
            archived(0, 'c', {{"MON", "CHA"}});
            archived(2, 'i', {{"CPIC", ""}});
        }
        else if (name == "ADD NPC")
        {
            archived(0, 'c', {{"MON", "CHA"}});
        }
        else if (name == "TREASURE" && !por::ecl_opcode(instruction.opcode, game_).variable_list)
        {
            constexpr unsigned random_items = 128;
            if (instruction.operands[7].value < random_items && instruction.operands[7].value != 0)
            {
                archived(7, 't', {{"ITEM", ""}});
            }
        }
    }

    void note(unsigned script, char kind, unsigned number, bool present)
    {
        ++references_;
        if (present || !missing_.emplace(script, kind, number).second)
        {
            return;
        }
        const auto listed = [&](const MissingRecord &row)
        {
            return row.game == game_ && row.script == script && row.kind == kind &&
                   row.number == number;
        };
        if (std::ranges::none_of(missing_records, listed))
        {
            fault(script,
                  std::string("names a missing record: ") + kind + " " + std::to_string(number));
        }
    }
};
} // namespace opengold::test
#endif
