# Security and safety

This is a private, experimental firmware project. The ESP32 HTTP UI is intended for trusted local users connected to its password-protected access point, not an exposed Internet service.

- Keep the Wi-Fi credentials private; do not publish full serial logs containing them.
- Do not forward the local HTTP service to the Internet or connect untrusted devices.
- Treat firmware updates and target slot replacement as potentially destructive. Verify hashes and make backups first.
- Report suspected vulnerabilities privately to the repository owner; do not post credentials, firmware dumps or sensitive device information in issues.

Software tests are not electrical, radio or product safety certification. The physical-device validation plan is in [docs/HARDWARE_TEST_PLAN.md](docs/HARDWARE_TEST_PLAN.md).
