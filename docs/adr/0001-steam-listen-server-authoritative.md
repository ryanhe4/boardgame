# Steam invites, listen server, server-authoritative rules

Games are played online between friends: one **Player** acts as **Host** on a Unreal listen server, and the others join through Steam invites (`OnlineSubsystemSteam`, test AppID 480 during development). The Host's game instance is the single authority over game state. Clients only send action requests, and the server validates and applies them. We chose Steam over EOS because PC board-game players mostly live on Steam and invites work out of the box. We chose a listen server over dedicated servers so we have no server hosting costs or operations.

## Considered Options

- **EOS**: free and engine-integrated, but needs Epic developer-portal setup, and our audience doesn't already have Epic friend lists.
- **Dedicated servers**: protect against a Host who cheats or disconnects, but cost money and ops work that a friends-only game doesn't justify.
- **Public matchmaking**: out of scope.

## Consequences

- If the Host leaves, the game ends. There is no host migration in the first version.
- Because every rule is validated on the server, a future AI opponent can submit actions through the same path as a human client.
