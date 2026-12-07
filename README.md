*This project has been created as part of the 42 curriculum by pfreire-, rmedeiro.*

# FT_IRC

An Internet Relay Chat (IRC) server with AI-powered agents.

## Description

FT_IRC is an implementation of an Internet Relay Chat (IRC) server written in C++98 and based on the IRC protocol specifications.

The server allows multiple clients to connect simultaneously, communicate through private messages, create and join channels, manage channel permissions, and interact with AI agents powered by [Ollama](https://ollama.com/).

Network communication is implemented using TCP sockets, non-blocking I/O, and a single epoll event loop, allowing the server to handle multiple connections without creating a separate thread or process for each client.

Users can connect with a standard IRC client or directly through a terminal. In addition to traditional IRC functionality, the server integrates locally hosted Large Language Models (LLMs) through Ollama. These AI agents (Bots) can hold conversations, maintain conversation history, and execute supported IRC commands on behalf of the requesting user.

The AI agents use individual text-based personality prompts and a large language model (LLM) to generate their responses. When an agent issues an IRC command, that command is executed through the requesting user's connection and is subject to that user's server and channel permissions.

## Architecture

Both IRC client sockets and Ollama connection sockets are monitored through the same event loop.

                    IRC Clients
                         |
                         | TCP
                         |
                  +--------------+
                  |  IRC Server  |
                  +--------------+
                         |
                  +--------------+
                  |  epoll loop  |
                  +--------------+
                    /          \
                   /            \
          Client sockets     Bot sockets
                 |                |
          IRC commands       HTTP requests
                 |                |
          Users/Channels        Ollama
                                  |
                                 LLM

## Instructions

### Requirements

- A C++ compiler and the usual build tools used by the project.
- `make`.
- An IRC client such as HexChat or `netcat` for a simple terminal connection.
- [Ollama](https://ollama.com/) running and configured if you want to use the AI agents.

### Compile

From the root of the repository, run:

```bash
make
```

### Run the server

Open a terminal and start the server with a port and a connection password:

```bash
./ircserv <port> <password>
```

`<port>` is the TCP port the server will listen on, and `<password>` is the password clients must provide when connecting.

### Stop the Server

Press:

```bash
Ctrl + C
```

The server also handles termination signals to release its resources and close active connections.

### Connect to the server

Open another terminal and connect using an IRC client configured for the server's address, port, and password. For a quick terminal-based connection, you can use:

```bash
nc -C localhost 8080
```

Replace `8080` with the port used to start the server. The `-C` option makes `netcat` send CRLF line endings, as expected by IRC protocol.

To test communication between multiple users, open several terminals and connect each one to the server.

### Connect Using HexChat

Configure a new network using the following information:

| Setting | Value |
|---|---|
| Server | 127.0.0.1 |
| Port | 6667 |
| Server password | password |
| Nickname | Your nickname |
| Username | Your username |
| SSL/TLS | Disabled |

Connect to the configured network.

HexChat automatically handles the IRC registration process.

### Register Your Client

After connecting, send the following commands in order:

```irc
PASS <password>
NICK <nickname>
USER <username> 0 0 :<real name>
```

| Command | Description |
|---|---|
| `PASS` | Authenticate using the server password. |
| `NICK` | Set a unique nickname. |
| `USER` | Provide a username and real name. |

Once registered, the server sends the IRC welcome replies, allowing the client to join channels and communicate with other users.

### Client Management

| Command | Description | Example |
|---|---|---|
| `NICK` | Change your nickname. | `NICK Ricardo` |
| `QUIT` | Disconnect from the server. | `QUIT :Goodbye!` |
| `AWAY` | Set an away message. | `AWAY :Be right back` |
| `AWAY` | Remove your away status. | `AWAY` |
| `PING` | Check server connectivity. | `PING :test` |

Nicknames must be unique and follow IRC naming rules. Nickname and channel matching is case-insensitive.

## Messaging

### Message Formatting

The `:` prefix identifies a trailing parameter, allowing messages to contain spaces.

```irc
PRIVMSG nick :Hello, how are you?
```

Single-word messages can also be sent without the colon:

```irc
PRIVMSG Pedro Hello
```

### Send Messages

| Description | Example |
|---|---|
| Private message | `PRIVMSG nick :Hello!` |
| Channel message | `PRIVMSG #channel :Hello everyone!` |
| Multiple users | `PRIVMSG nick1,nick2 :Hello!` |
| Multiple channels | `PRIVMSG #channel1,#channel2 :Hello!` |
| Mixed targets | `PRIVMSG nick1,nick2,#channel :Hello!` |

Channel messages are distributed to the other channel members. Multiple targets must be separated by commas.

### Case-Insensitive Targets

The following commands target the same user:

```irc
PRIVMSG Nick :Hello
PRIVMSG NICK :Hello
PRIVMSG nick :Hello
```

The same behavior applies to channel names.

## Channel Management

### Create or Join a Channel

| Description | Example |
|---|---|
| Join or create a channel | `JOIN #channel` |
| Join multiple channels | `JOIN #channel1,#channel2` |
| Join or create a channel with a key | `JOIN #channel key` |
| Join multiple protected channels | `JOIN #channel1,#channel2 key1,key2` |

If a channel does not exist, it is created automatically, and the first user becomes its channel operator.

### Leave a Channel

| Description | Example |
|---|---|
| Leave a channel | `PART #channel` |
| Leave with a reason | `PART #channel :Goodbye!` |
| Leave multiple channels | `PART #channel1,#channel2` |

### Manage Channel Topics

| Description | Example |
|---|---|
| View the current topic | `TOPIC #channel` |
| Set or change the topic | `TOPIC #channel :Welcome to 42 Lisboa!` |
| Remove the topic | `TOPIC #channel :` |

Topic modification may be restricted to channel operators using mode `+t`.

### Manage Channel Members

| Command | Description | Example |
|---|---|---|
| `NAMES` | List channel members. | `NAMES #channel` |
| `INVITE` | Invite a user to a channel. | `INVITE nick #channel` |
| `KICK` | Remove a user from a channel. | `KICK #channel nick` |
| `KICK` | Remove a user with a reason. | `KICK #channel nick :Breaking rules` |

Channel operators are identified by the `@` prefix in the member list. Kicking a user removes them from the channel without disconnecting them from the server.

## Channel Modes

Channel modes allow operators to manage channel access, permissions, and behavior.

### View Current Channel Modes

```irc
MODE #channel
```

### Supported Modes

Use `+` to enable a mode and `-` to disable it.

| Mode | Description | Enable | Disable |
|---|---|---|---|
| `i` | Invitation-only channel | `+i` | `-i` |
| `t` | Operator-only topic changes | `+t` | `-t` |
| `k` | Channel password | `+k secret` | `-k` |
| `o` | Channel operator privileges | `+o nick` | `-o nick` |
| `l` | Channel user limit | `+l 10` | `-l` |
| `b` | Channel ban mask | `+b nick` | `-b nick` |
| `n` | Prevent external messages | `+n` | `-n` |

All mode changes follow this syntax:

```irc
MODE <channel> <modes> [parameters]
```

### Combine Multiple Modes

Multiple modes can be modified in a single command.

| Example | Description |
|---|---|
| `MODE #school +it` | Enable invitation-only and topic restriction. |
| `MODE #school -it` | Disable both modes. |
| `MODE #school +i-t` | Enable invitation-only and disable topic restriction. |
| `MODE #school +kl secret 10` | Set a password and user limit. |
| `MODE #school -k+l 20` | Remove the password and set a user limit. |
| `MODE #school +oo nick1 nick2` | Promote two users to operators. |
| `MODE #school +o-o nick1 nick2` | Promote Pedro and demote Maria. |

Parameters must follow the order of their corresponding mode flags.

### Channel Ban Masks

Ban masks follow the `nickname!username@hostname` format and support wildcard matching.

| Wildcard | Description |
|---|---|
| `*` | Matches zero or more characters. |
| `?` | Matches exactly one character. |

| Description | Example |
|---|---|
| Ban a nickname | `MODE #channel +b nick` |
| Ban using a full mask | `MODE #channel +b Nick!*@*` |
| Ban using wildcards | `MODE #channel +b Nick*!*@*` |
| Remove a ban | `MODE #channel -b Nick` |
| View the ban list | `MODE #channel +b` |

Banned users cannot join or send messages to the channel. Adding a ban does not automatically kick existing members.

## User Information

| Command | Description | Example |
|---|---|---|
| `WHO` | List connected users. | `WHO` |
| `WHO` | List users in a channel. | `WHO #channel` |
| `WHO` | Search using wildcards. | `WHO Ni*` |
| `WHOIS` | Display detailed user information. | `WHOIS Nick` |
| `WHOIS` | Query multiple users. | `WHOIS Nick1,Nick2` |

## Server Administration

These commands provide additional server management functionality.

| Command | Description | Example |
|---|---|---|
| `OPER` | Authenticate as a server operator. | `OPER <username> <password>` |
| `KILL` | Disconnect a user from the server. | `KILL Nick :Breaking rules` |
| `RESTART` | Restart the IRC server. | `RESTART` |

`KILL` and `RESTART` require server operator privileges.

## Help

The server includes a built-in help system for consulting available commands and their syntax.

| Command | Description |
|---|---|
| `HELP` | Display general help. |
| `HELP CMDS` | List available commands. |
| `HELP MODES` | Display supported channel modes. |
| `HELP JOIN` | Display help for a specific command. |
| `HELP PRIVMSG` | Display messaging instructions. |
| `HELP MODE` | Display channel mode instructions. |


## AI-Powered Agents

Our FT_IRC integrates AI-powered agents using [Ollama](https://ollama.com/), allowing users to interact with locally hosted Large Language Models (LLMs) directly through IRC.

Agents are integrated into the server and use the same non-blocking `epoll` event loop as regular IRC clients.

### Install and Configure Ollama

Install Ollama by following the instructions available at [ollama.com/download](https://ollama.com/download).

The server uses the `qwen3:latest` language model, the same as 42 Lisboa Computers.

| Description | Command |
|---|---|
| Download the model | `ollama pull qwen3:latest` |
| List installed models | `ollama list` |
| Start Ollama | `ollama serve` |
| Verify the connection | `curl http://127.0.0.1:11434/api/tags` |
| Test the model directly | `ollama run qwen3:latest` |

If Ollama is already running as a background service, starting it manually is unnecessary.

The IRC server communicates with Ollama through `http://127.0.0.1:11434`, using the `/api/chat` endpoint.

### Manage AI Agents

| Command | Description |
|---|---|
| `BOTLIST` | List available AI agents. |
| `BOTADD` | Register a new AI agent. |
| `BOTDEL` | Remove an existing AI agent. |
| `HELP BOTADD` | Display bot creation instructions. |
| `HELP BOTDEL` | Display bot removal instructions. |

### Talk to an AI Agent

Communicate with an agent using the standard `PRIVMSG` command:

```irc
PRIVMSG <bot_name> :<message>
```

| Description | Example |
|---|---|
| Start a conversation | `PRIVMSG Miku :Hello!` |
| Ask a question | `PRIVMSG Miku :How does TCP work?` |
| Generate creative content | `PRIVMSG Miku :Tell me a story` |
| Explain a concept | `PRIVMSG Miku :Explain object-oriented programming` |
| Request an IRC action | `PRIVMSG Miku :Join channel #school` |

The agent generates responses based on its personality, conversation history, and the selected language model.

### Conversation Memory

AI agents maintain conversation history to provide contextual responses.

```irc
PRIVMSG Miku :My favorite programming language is C++
PRIVMSG Miku :What is my favorite programming language?
```

Each agent maintains its own conversation memory. User-specific memory is cleared when the corresponding client disconnects.

### Bot Personalities

Each agent uses a text-based personality configuration file combined with shared instructions.

The default Miku personality is stored in:

```text
bots/Miku.conf
```

Personality configurations define the agent's communication style, behavior, personality traits, and instructions for interpreting IRC commands.

### Execute IRC Commands Through AI

AI agents can translate natural language requests into supported IRC commands.

For example:

```irc
PRIVMSG Miku :Join channel #42
```

The agent may generate the following IRC command:

```irc
JOIN #42
```

The server recognizes and executes the command on behalf of the requesting user.

| Natural Language Request | Expected IRC Command |
|---|---|
| Join channel #42 | `JOIN #42` |
| Leave channel #42 | `PART #42` |
| List members of #42 | `NAMES #42` |
| Show connected users | `WHO` |
| Show information about Nick | `WHOIS Nick` |
| Send hello to Nick | `PRIVMSG Nick :Hello` |
| Invite Nick to #42 | `INVITE Nick #42` |
| Change the topic to Welcome | `TOPIC #42 :Welcome` |
| Make Nick a channel operator | `MODE #42 +o Nick` |
| Enable invitation-only mode | `MODE #42 +i` |
| Set a channel limit of 10 users | `MODE #42 +l 10` |

To perform any of these actions, send the corresponding request to the agent using `PRIVMSG`.

### Permissions and Limitations

AI agents are not independent IRC clients. Generated commands are executed through the requesting user's connection and remain subject to their existing server and channel permissions.

Agents cannot bypass IRC permission checks. Since LLM responses are probabilistic, generated commands and responses may not always match the requested action.

### AI Request Lifecycle

| Step | Description |
|---|---|
| 1 | The user sends a message to an AI agent. |
| 2 | The server creates a non-blocking socket to Ollama. |
| 3 | An HTTP request containing the prompt and conversation history is sent. |
| 4 | Ollama generates and returns a response. |
| 5 | The server processes the response and sends a message or executes a supported IRC command. |
| 6 | Conversation memory is updated and the request socket is closed. |

All network communication is handled through the server's existing `epoll` event loop, allowing other clients to continue interacting while AI requests are being processed.

### IRC Protocol References

- [RFC 1459 — Internet Relay Chat Protocol](https://www.rfc-editor.org/rfc/rfc1459)
- [RFC 2812 — Internet Relay Chat: Client Protocol](https://www.rfc-editor.org/rfc/rfc2812)
- [RFC 2813 — Internet Relay Chat: Server Protocol](https://www.rfc-editor.org/rfc/rfc2813)
- [Modern IRC Client Protocol](https://modern.ircdocs.horse/)

### Networking and Socket Programming

- [Network Fundamentals — Portland State University](https://web.cecs.pdx.edu/~dmcgrath/courses/networking.html)
- [Beej's Guide to Network Programming](https://beej.us/guide/bgnet/)
- [Socket Programming in C — GeeksforGeeks](https://www.geeksforgeeks.org/c/socket-programming-cc/)

### System Calls and API Documentation

| Function | Documentation |
|---|---|
| `socket()` | [socket(2)](https://man7.org/linux/man-pages/man2/socket.2.html) |
| `setsockopt()` | [setsockopt(2)](https://man7.org/linux/man-pages/man2/setsockopt.2.html) |
| `bind()` | [bind(2)](https://man7.org/linux/man-pages/man2/bind.2.html) |
| `listen()` | [listen(2)](https://man7.org/linux/man-pages/man2/listen.2.html) |
| `accept()` | [accept(2)](https://man7.org/linux/man-pages/man2/accept.2.html) |
| `connect()` | [connect(2)](https://man7.org/linux/man-pages/man2/connect.2.html) |
| `fcntl()` | [fcntl(2)](https://man7.org/linux/man-pages/man2/fcntl.2.html) |
| `poll()` | [poll(2)](https://man7.org/linux/man-pages/man2/poll.2.html) |
| `epoll()` | [epoll(7)](https://man7.org/linux/man-pages/man7/epoll.7.html) |
| `epoll_create()` | [epoll_create(2)](https://man7.org/linux/man-pages/man2/epoll_create.2.html) |
| `epoll_ctl()` | [epoll_ctl(2)](https://man7.org/linux/man-pages/man2/epoll_ctl.2.html) |
| `epoll_wait()` | [epoll_wait(2)](https://man7.org/linux/man-pages/man2/epoll_wait.2.html) |
| `recv()` | [recv(2)](https://man7.org/linux/man-pages/man2/recv.2.html) |
| `send()` | [send(2)](https://man7.org/linux/man-pages/man2/send.2.html) |
| `close()` | [close(2)](https://man7.org/linux/man-pages/man2/close.2.html) |
| `sigaction()` | [sigaction(2)](https://man7.org/linux/man-pages/man2/sigaction.2.html) |

### Artificial Intelligence and Ollama

- [Ollama](https://ollama.com/)
- [Ollama Documentation](https://docs.ollama.com/)
- [Qwen3 Model](https://ollama.com/library/qwen3)

## AI Usage

AI was used in the following parts of the project:

- **Bot personalities:** AI was used to generate and refine the text-based personality configurations that define how individual agents behave and communicate.
- **Bot responses at runtime:** The agents use locally hosted LLM through Ollama as their conversational engine.
- **Natural language interpretation:** AI agents interpret user requests and generate supported IRC commands.
- **Code completion:** AI-assisted code completion was used while implementing parts of the source code.
- **Technical research:** AI was used to explore networking concepts, IRC protocol behavior, C++ implementation approaches, and debugging strategies.
- **Documentation:** AI was used to improve the organization, formatting, explanations, and examples provided in this README.

The AI agents are an integrated feature of the project rather than independent IRC users.

Supported commands generated by an agent are executed on behalf of the requesting user and remain subject to that user's server and channel permissions.

AI-generated suggestions and responses may contain errors and should be reviewed and validated.
