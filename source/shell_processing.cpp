#include "shell_processing.h"

#include "logger.h"

#include <iopshell/defines.h>
#include <map>
#include <mutex>
#include <string>
#include <vector>
#include <wums/exports.h>

#include <string>
#include <vector>

namespace {
    class ConsoleTable {
    public:
        enum Alignment { LEFT,
                         RIGHT };

        // Added `maxWidth` (0 means no limit, dynamically stretches)
        void AddColumn(const std::string &title, const Alignment align = LEFT, size_t maxWidth = 0) {
            mCols.push_back({title, align, title.length(), maxWidth});
        }

        void AddRow(const std::vector<std::string> &rowData) {
            if (rowData.size() != mCols.size()) return;
            mRows.push_back(rowData);
            updateWidths(rowData);
        }

        void AddFooter(const std::vector<std::string> &footerData) {
            if (footerData.size() != mCols.size()) return;
            mFooter = footerData;
            updateWidths(footerData);
        }

        void Print() {
            PrintSeparator();

            // Print Header
            OSReport("|");
            for (const auto &col : mCols) printCell(col.title, col.width, col.align);
            OSReport("\n");

            PrintSeparator();

            size_t totalWidth = 1;
            for (const auto &col : mCols) {
                totalWidth += col.width + 3;
            }
            std::string border(totalWidth, '-');

            // Print Rows (Multi-line support)
            for (const auto &row : mRows) {
                PrintRowWrapped(row);
                OSReport("%s\n", border.c_str());
            }

            // Print Footer
            if (!mFooter.empty()) {
                PrintSeparator();
                PrintRowWrapped(mFooter);
            }
        }

    private:
        struct Column {
            std::string title;
            Alignment align;
            size_t width;
            size_t maxWidth;
        };

        std::vector<Column> mCols;
        std::vector<std::vector<std::string>> mRows;
        std::vector<std::string> mFooter;

        void updateWidths(const std::vector<std::string> &data) {
            for (size_t i = 0; i < mCols.size(); ++i) {
                size_t len = data[i].length();
                // Cap the column width if a maxWidth is set
                if (mCols[i].maxWidth > 0 && len > mCols[i].maxWidth) {
                    len = mCols[i].maxWidth;
                }
                if (len > mCols[i].width) {
                    mCols[i].width = len;
                }
            }
        }

        void PrintSeparator() const {
            OSReport("|");
            for (const auto &col : mCols) {
                std::string line(col.width + 2, '-');
                OSReport("%s|", line.c_str());
            }
            OSReport("\n");
        }

        static void printCell(const std::string &text, const size_t width, const Alignment align) {
            if (align == LEFT) OSReport(" %-*s |", static_cast<int>(width), text.c_str());
            else
                OSReport(" %*s |", static_cast<int>(width), text.c_str());
        }

        // --- New Text Wrapping Logic ---
        void PrintRowWrapped(const std::vector<std::string> &row) {
            std::vector<std::vector<std::string>> wrappedCells(row.size());
            size_t maxLines = 1;

            // Step 1: Wrap text for each cell in the row
            for (size_t i = 0; i < row.size(); ++i) {
                wrappedCells[i] = WrapText(row[i], mCols[i].width);
                if (wrappedCells[i].size() > maxLines) {
                    maxLines = wrappedCells[i].size();
                }
            }

            // Step 2: Print the row line-by-line
            for (size_t lineIdx = 0; lineIdx < maxLines; ++lineIdx) {
                OSReport("|");
                for (size_t colIdx = 0; colIdx < row.size(); ++colIdx) {
                    std::string cellText = "";
                    if (lineIdx < wrappedCells[colIdx].size()) {
                        cellText = wrappedCells[colIdx][lineIdx];
                    }
                    printCell(cellText, mCols[colIdx].width, mCols[colIdx].align);
                }
                OSReport("\n");
            }
        }

        static std::vector<std::string> WrapText(std::string text, size_t maxWidth) {
            std::vector<std::string> lines;
            if (text.empty()) {
                lines.push_back("");
                return lines;
            }

            // If maxWidth is 0 (unlimited), just return the raw string
            if (maxWidth == 0) {
                lines.push_back(text);
                return lines;
            }

            // Wrap text by spaces
            while (text.length() > maxWidth) {
                size_t spaceIndex = text.rfind(' ', maxWidth);
                if (spaceIndex == std::string::npos || spaceIndex == 0) {
                    // No space found within limit, force break the word
                    lines.push_back(text.substr(0, maxWidth));
                    text = text.substr(maxWidth);
                } else {
                    // Break at the last found space
                    lines.push_back(text.substr(0, spaceIndex));
                    text = text.substr(spaceIndex + 1);
                }
            }
            if (!text.empty()) {
                lines.push_back(text);
            }
            return lines;
        }
    };
} // namespace


struct CommandEntry {
    IOPShell_CommandCallback cb = {};
    std::string description;
    std::string usage;
    bool showInHelp = false;
};

namespace {
    int GetNextToken(char **token_out, char **cursor_ptr) {
        char *read = *cursor_ptr;

        while (*read == ' ' || *read == '\t' || *read == '\r' || *read == '\n') {
            read++;
        }

        if (*read == '\0') {
            *token_out  = nullptr;
            *cursor_ptr = read;
            return 0;
        }

        // Check for Quoted String
        if (*read == '"') {
            read++;
            *token_out  = read;
            char *write = read;

            while (*read != '\0') {
                if (*read == '"') {
                    // Closing quote found: We are done!
                    read++;
                    break;
                }

                if (*read == '\\') {
                    read++; // Skip the '\'
                    if (*read == '\0') break;

                    // This shifts text left, overwriting the '\'
                    *write++ = *read++;
                } else {
                    // Normal character: Copy it (handle shift if needed)
                    *write++ = *read++;
                }
            }

            *write      = '\0';
            *cursor_ptr = read;
            return (int) (write - *token_out);
        } else {
            *token_out = read;

            // Scan until whitespace or end of string
            while (*read != '\0' && *read != ' ' && *read != '\t' && *read != '\r' && *read != '\n') {
                read++;
            }

            // Null-terminate if we are not at end yet
            if (*read != '\0') {
                *read = '\0';
                read++;
            }

            *cursor_ptr = read;
            return (int) (read - *token_out);
        }
    }

    std::recursive_mutex sRegistryMutex;
    std::map<std::string, CommandEntry> sRegistry;
} // namespace

extern "C" {

IOPShellModule_Error Shell_AddCommand(const char *cmdName, const IOPShell_CommandCallback cb, const char *description, const char *usage, bool showInHelp) {
    if (cmdName == nullptr || cb == nullptr) {
        return IOPSHELL_MODULE_ERROR_INVALID_ARGUMENT;
    }
    std::lock_guard lock(sRegistryMutex);

    if (sRegistry.contains(cmdName)) {
        return IOPSHELL_MODULE_ERROR_ALREADY_EXISTS;
    }

    DEBUG_FUNCTION_LINE_VERBOSE("Add cmd \"%s\" \"%s\" \"%s\": %p", cmdName, description, usage, cb);
    sRegistry[cmdName] = {cb, (description ? description : ""), (usage ? usage : ""), showInHelp};
    return IOPSHELL_MODULE_ERROR_SUCCESS;
}

IOPShellModule_Error Shell_RemoveCommand(const char *cmdName) {
    if (!cmdName) {
        return IOPSHELL_MODULE_ERROR_INVALID_ARGUMENT;
    }
    std::lock_guard lock(sRegistryMutex);
    sRegistry.erase(cmdName);
    return IOPSHELL_MODULE_ERROR_SUCCESS;
}

IOPShellModule_Error Shell_ListCommands(IOPShellModule_CommandEntry *outList, const uint32_t bufferSize, uint32_t *outCount) {
    if (outList == nullptr) {
        if (outCount == nullptr) {
            return IOPSHELL_MODULE_ERROR_INVALID_ARGUMENT;
        }
        std::lock_guard lock(sRegistryMutex);
        *outCount = sRegistry.size();
        return IOPSHELL_MODULE_ERROR_SUCCESS;
    }
    uint32_t i = 0;
    if (bufferSize > 0) {
        std::lock_guard lock(sRegistryMutex);
        for (const auto &[name, entry] : sRegistry) {
            if (i >= bufferSize) {
                break;
            }

            IOPShellModule_CommandEntry *userEntry = &outList[i];

            strncpy(userEntry->command, name.c_str(), IOPSHELL_MAX_CMD_NAME - 1);
            userEntry->command[IOPSHELL_MAX_CMD_NAME - 1] = '\0';

            strncpy(userEntry->description, entry.description.c_str(), IOPSHELL_MAX_CMD_DESC - 1);
            userEntry->description[IOPSHELL_MAX_CMD_DESC - 1] = '\0';

            strncpy(userEntry->usage, entry.usage.c_str(), IOPSHELL_MAX_CMD_USAGE - 1);
            userEntry->usage[IOPSHELL_MAX_CMD_USAGE - 1] = '\0';

            userEntry->callback    = entry.cb;
            userEntry->shownInHelp = entry.showInHelp;

            i++;
        }
    }
    if (outCount) {
        *outCount = i;
    }
    return IOPSHELL_MODULE_ERROR_SUCCESS;
}

IOPShellModule_Error Shell_Process(char *commandLine) {
    if (!commandLine) return IOPSHELL_MODULE_ERROR_INVALID_ARGUMENT;
    std::vector<char *> argv;
    char *cursor = commandLine;
    char *token  = nullptr;

    // Ignored first token. Inputs are expected prefixed with "aroma "
    if (GetNextToken(&token, &cursor) == 0) {
        return IOPSHELL_MODULE_ERROR_SUCCESS;
    }

    while (true) {
        if (const int len = GetNextToken(&token, &cursor); len == 0) {
            break;
        }
        argv.push_back(token);
    }

    if (argv.empty()) {
        return IOPSHELL_MODULE_ERROR_SUCCESS;
    }

    const std::string cmd = argv[0];

    // --- Built-in Help Command ---
    if (cmd == "help") {
        OSReport("--- Available Commands ---\n");
        ConsoleTable table;

        // Setup Columns: "Title", Alignment, MaxWidth
        table.AddColumn("Command", ConsoleTable::LEFT, 20);
        table.AddColumn("Description", ConsoleTable::LEFT, 70);
        table.AddColumn("Usage", ConsoleTable::LEFT, 70);

        // Add the help command itself
        table.AddRow({"help", "Lists all available commands", ""});

        // Iterate through registry
        std::lock_guard lock(sRegistryMutex);
        for (const auto &[cmdName, cmdEntry] : sRegistry) {
            if (!cmdEntry.showInHelp) continue;
            table.AddRow({cmdName, cmdEntry.description, cmdEntry.usage});
        }

        table.Print();
        return IOPSHELL_MODULE_ERROR_SUCCESS;
    }

    {
        // Recursive Lock: Held for the duration of the command.
        std::lock_guard lock(sRegistryMutex);

        if (const auto it = sRegistry.find(cmd); it != sRegistry.end()) {
            // Safety: Copy the function pointer to a local variable first.
            // This ensures that even if 'it' is invalidated (e.g., if the callback removes itself),
            // we aren't dereferencing an invalid iterator.
            const IOPShell_CommandCallback cb = it->second.cb;

            // Add safety nullptr at the end of argv
            argv.push_back(nullptr);

            cb(static_cast<int>(argv.size() - 1), argv.data());
        } else {
            DEBUG_FUNCTION_LINE_ERR("Unknown command: '%s'. Type 'aroma help' for list.", cmd.c_str());
        }
    }

    return IOPSHELL_MODULE_ERROR_SUCCESS;
}

IOPShellModule_Error Shell_GetVersion(IOPShellModule_APIVersion *outVersion) {
    if (outVersion == nullptr) {
        return IOPSHELL_MODULE_ERROR_INVALID_ARGUMENT;
    }
    *outVersion = 1;
    return IOPSHELL_MODULE_ERROR_SUCCESS;
}

WUMS_EXPORT_FUNCTION_EX(Shell_AddCommand, IOPShellModule_AddCommand);
WUMS_EXPORT_FUNCTION_EX(Shell_RemoveCommand, IOPShellModule_RemoveCommand);
WUMS_EXPORT_FUNCTION_EX(Shell_Process, IOPShellModule_ProcessCommand);
WUMS_EXPORT_FUNCTION_EX(Shell_GetVersion, IOPShellModule_GetVersion);
WUMS_EXPORT_FUNCTION_EX(Shell_ListCommands, IOPShellModule_ListCommands);
}