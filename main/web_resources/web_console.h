#pragma once

#define WEB_CONSOLE_HTML                                                                                   \
    "<!DOCTYPE html>\n"                                                                                    \
    "<html>\n"                                                                                             \
    "\n"                                                                                                   \
    "<head>\n"                                                                                             \
    "    <meta charset=\"utf-8\">\n"                                                                       \
    "    <title>Terminal</title>\n"                                                                        \
    "    <style>\n"                                                                                        \
    "        html,\n"                                                                                      \
    "        body {\n"                                                                                     \
    "            height: 100%;\n"                                                                          \
    "            margin: 0;\n"                                                                             \
    "            background: black;\n"                                                                     \
    "            color: white;\n"                                                                          \
    "            font-family: monospace;\n"                                                                \
    "        }\n"                                                                                          \
    "\n"                                                                                                   \
    "        #terminal {\n"                                                                                \
    "            height: calc(100% - 40px);\n"                                                             \
    "            width: 100%;\n"                                                                           \
    "            padding: 10px;\n"                                                                         \
    "            box-sizing: border-box;\n"                                                                \
    "            background: black;\n"                                                                     \
    "            color: white;\n"                                                                          \
    "            font-family: monospace;\n"                                                                \
    "            white-space: pre-wrap;\n"                                                                 \
    "            overflow-y: auto;\n"                                                                      \
    "        }\n"                                                                                          \
    "\n"                                                                                                   \
    "        #input-container {\n"                                                                         \
    "            display: flex;\n"                                                                         \
    "            width: 100%;\n"                                                                           \
    "            height: 40px;\n"                                                                          \
    "            box-sizing: border-box;\n"                                                                \
    "            padding: 5px;\n"                                                                          \
    "            background: black;\n"                                                                     \
    "            align-items: center;\n"                                                                   \
    "        }\n"                                                                                          \
    "\n"                                                                                                   \
    "        #prompt {\n"                                                                                  \
    "            margin-right: 5px;\n"                                                                     \
    "            color: white;\n"                                                                          \
    "            font-family: monospace;\n"                                                                \
    "            font-size: 1em;\n"                                                                        \
    "        }\n"                                                                                          \
    "\n"                                                                                                   \
    "        #input {\n"                                                                                   \
    "            flex: 1;\n"                                                                               \
    "            height: 100%;\n"                                                                          \
    "            color: white;\n"                                                                          \
    "            background: black;\n"                                                                     \
    "            border: none;\n"                                                                          \
    "            outline: none;\n"                                                                         \
    "            font-family: monospace;\n"                                                                \
    "            font-size: 1em;\n"                                                                        \
    "        }\n"                                                                                          \
    "    </style>\n"                                                                                       \
    "</head>\n"                                                                                            \
    "\n"                                                                                                   \
    "<body>\n"                                                                                             \
    "    <div id=\"terminal\"></div>\n"                                                                    \
    "    <!-- <input id=\"input\" autofocus /> -->\n"                                                      \
    "    <div id=\"input-container\">\n"                                                                   \
    "        <span id=\"prompt\">&gt;</span>\n"                                                            \
    "        <input id=\"input\" type=\"text\" autofocus />\n"                                             \
    "    </div>\n"                                                                                         \
    "\n"                                                                                                   \
    "\n"                                                                                                   \
    "    <script>\n"                                                                                       \
    "        const term = document.getElementById(\"terminal\");\n"                                        \
    "        const input = document.getElementById(\"input\");\n"                                          \
    "\n"                                                                                                   \
    "        let ws;\n"                                                                                    \
    "        let ws_connected = false;\n"                                                                  \
    "\n"                                                                                                   \
    "        var command_history = [\"\"]; // Holds the command history for up/down arrow use\n"           \
    "        var command_history_idx = 0; // Holds the current position in history\n"                      \
    "\n"                                                                                                   \
    "\n"                                                                                                   \
    "        function write(text) {\n"                                                                     \
    "            // Check if we're at the bottom\n"                                                        \
    "            const atBottom = terminal.scrollHeight - terminal.scrollTop === terminal.clientHeight;\n" \
    "\n"                                                                                                   \
    "            // Append new line\n"                                                                     \
    "            terminal.innerText += text;\n"                                                            \
    "\n"                                                                                                   \
    "            // Scroll down only if we were already at the bottom\n"                                   \
    "            if (atBottom) {\n"                                                                        \
    "                terminal.scrollTop = terminal.scrollHeight;\n"                                        \
    "            }\n"                                                                                      \
    "        }\n"                                                                                          \
    "\n"                                                                                                   \
    "        function writeLine(text) {\n"                                                                 \
    "            write(text + \"\\n\");\n"                                                                 \
    "        }\n"                                                                                          \
    "\n"                                                                                                   \
    "        function connect() {\n"                                                                       \
    "            const wsUrl = `ws://${window.location.host}/ws`;\n"                                       \
    "            //const wsUrl = `ws://10.0.0.102/ws`;\n"                                                  \
    "            ws = new WebSocket(wsUrl);\n"                                                             \
    "\n"                                                                                                   \
    "            ws.onopen = () => {\n"                                                                    \
    "                writeLine(\"Connected to device.\");\n"                                               \
    "                ws_connected = true;\n"                                                               \
    "            };\n"                                                                                     \
    "            ws.onmessage = (event) => {\n"                                                            \
    "                write(event.data);\n"                                                                 \
    "                console.log(event.data);\n"                                                           \
    "            };\n"                                                                                     \
    "            ws.onclose = () => {\n"                                                                   \
    "                write(\"Terminal disconnected from device.\");\n"                                     \
    "                ws_connected = false;\n"                                                              \
    "            };\n"                                                                                     \
    "            ws.onerror = (err) => write(\"Websocket error.\");\n"                                     \
    "        }\n"                                                                                          \
    "\n"                                                                                                   \
    "        function waitForConnection(socket) {\n"                                                       \
    "            return new Promise((resolve, reject) => {\n"                                              \
    "                if (socket.readyState === WebSocket.OPEN) {\n"                                        \
    "                    resolve();\n"                                                                     \
    "                    return;\n"                                                                        \
    "                }\n"                                                                                  \
    "\n"                                                                                                   \
    "                socket.addEventListener(\"open\", () => {\n"                                          \
    "                    resolve();\n"                                                                     \
    "                });\n"                                                                                \
    "\n"                                                                                                   \
    "                socket.addEventListener(\"error\", (err) => {\n"                                      \
    "                    reject(err);\n"                                                                   \
    "                });\n"                                                                                \
    "            });\n"                                                                                    \
    "        }\n"                                                                                          \
    "\n"                                                                                                   \
    "        async function run() {\n"                                                                     \
    "\n"                                                                                                   \
    "            // Set up terminal\n"                                                                     \
    "            input.value = \"\"\n"                                                                     \
    "            document.addEventListener('click', () => input.focus());\n"                               \
    "            document.addEventListener('keydown', () => input.focus());\n"                             \
    "\n"                                                                                                   \
    "            // Connect websocket\n"                                                                   \
    "            writeLine(\"Waiting to connect to device...\");\n"                                        \
    "            connect();\n"                                                                             \
    "            await waitForConnection(ws);\n"                                                           \
    "\n"                                                                                                   \
    "            input.addEventListener(\"keydown\", (e) => {\n"                                           \
    "                if (!ws_connected) {\n"                                                               \
    "                    return;\n"                                                                        \
    "                }\n"                                                                                  \
    "\n"                                                                                                   \
    "                if (e.key === \"Enter\") {\n"                                                         \
    "                    const command = input.value.trim();\n"                                            \
    "                    input.value = \"\";\n"                                                            \
    "\n"                                                                                                   \
    "                    if (command.length > 0) {\n"                                                      \
    "                        // Remove the command form the history, if its already in there\n"            \
    "                        const to_remove = command_history.indexOf(command);\n"                        \
    "                        if (to_remove !== -1) {\n"                                                    \
    "                            command_history.splice(to_remove, 1);\n"                                  \
    "                        }\n"                                                                          \
    "\n"                                                                                                   \
    "                        // Add the command to the history\n"                                          \
    "                        command_history.push(command);\n"                                             \
    "\n"                                                                                                   \
    "                        // Execute command\n"                                                         \
    "                        ws.send(command);\n"                                                          \
    "                        console.log(command);\n"                                                      \
    "                    }\n"                                                                              \
    "\n"                                                                                                   \
    "                    // Update history index\n"                                                        \
    "                    command_history_idx = command_history.length;\n"                                  \
    "\n"                                                                                                   \
    "                    term.scrollTop = term.scrollHeight; // auto-scroll\n"                             \
    "\n"                                                                                                   \
    "\n"                                                                                                   \
    "                } else if (e.key == \"ArrowUp\") {\n"                                                 \
    "                    command_history_idx--;\n"                                                         \
    "                    if (command_history_idx < 0) {\n"                                                 \
    "                        command_history_idx = 0;\n"                                                   \
    "                    }\n"                                                                              \
    "                    input.value = command_history[command_history_idx];\n"                            \
    "                } else if (e.key == \"ArrowDown\") {\n"                                               \
    "                    command_history_idx++;\n"                                                         \
    "                    if (command_history_idx >= command_history.length) {\n"                           \
    "                        command_history_idx = command_history.length - 1;\n"                          \
    "                    }\n"                                                                              \
    "                    input.value = command_history[command_history_idx];\n"                            \
    "                }\n"                                                                                  \
    "            });\n"                                                                                    \
    "        }\n"                                                                                          \
    "\n"                                                                                                   \
    "        run();\n"                                                                                     \
    "    </script>\n"                                                                                      \
    "</body>\n"                                                                                            \
    "\n"                                                                                                   \
    "</html>\n"                                                                                            \
    ""
