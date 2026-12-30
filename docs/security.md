# Privacy and access

- Run the proxy as the user who owns the Codex sessions. It reads local session records, which can contain sensitive content. It exports selected usage and activity metadata, including model names. Messages, paths, command arguments and tool output stay off the wire.
- Use a random dedicated bearer token. Keep it outside Git and avoid sharing terminal output or portal screenshots. The board stores network settings and the proxy token in flash. Reset settings before passing the device to someone else.
- Change the default AP password immediately. Bind to loopback for local testing. For a board, bind to a trusted private interface and restrict the port to the device. Plain HTTP exposes the token on the network. Use a trusted HTTPS reverse proxy for encrypted transport. The firmware trusts ISRG Root X1.
- Keep session files for different accounts separate. The proxy selects the most recent readings across the entire configured session directory.
