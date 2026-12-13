# Security

- No network code: no sockets, nothing listens on any port. Processes talk only through local QNX message passing.
- No system(), popen() or shell execution in the C code.
- No secrets, keys or credentials in this repository.
- The demo script reaches the test VM only through ssh on 127.0.0.1.
