# BookOrbit integration tests

These tests run the OrbitInk simulator against a real BookOrbit server in Docker. They cover reading progress, bookmarks, highlights, catalog downloads and the local library.

The test server uses PostgreSQL and a generated library, not a personal BookOrbit account. Each scenario gets its own simulated SD card.

## Run locally

Install PlatformIO and a Docker-compatible runtime first. From the repository root:

```sh
PIO=~/.platformio/penv/bin/pio test/integration/run_local.sh
```

To run the scenarios separately after building and seeding the test server:

```sh
python3 test/integration/harness/run_scenarios.py --list
python3 test/integration/harness/run_scenarios.py --area catalog
python3 test/integration/harness/run_scenarios.py --scenario sync_progress_pull -v
python3 test/integration/harness/run_scenarios.py --shard 2/5
```

CI runs the scenarios in five shards (`--shard K/5`), each job against its own freshly
seeded server. The split balances the durations in
[harness/scenario_durations.json](harness/scenario_durations.json) (seconds per scenario,
median of successful runs 50635516209, 50640513139 and 50646757649). A scenario missing there counts as 20 s. `--print-shards 5` shows the split,
and [ci/test_scenario_shards.py](ci/test_scenario_shards.py) checks that the shards together
run every scenario exactly once.

The default simulator is `eego-a4-simulator`. Set `ORBITINK_SIM_ENV` to use another built profile.

## How it works

[Docker Compose](docker-compose.yml) starts BookOrbit and its database on localhost. [The seeder](seed/seed.py) imports generated EPUBs and simulates another reader; [the harness](harness/run_scenarios.py) checks both the SD card and the server. Scenario code is in [harness/scenarios](harness/scenarios/).

The `tls` scenarios put a local TLS front, with certificates made by `openssl` at run time, between the simulator and the test server. They check that a certificate for another address or from an unknown authority is refused before any request is sent, and that the same card then syncs through a trusted one. The simulator's HTTP client is curl, so these runs prove the app's handling of a refused certificate; the readers' own check, through Mbed TLS, is covered by the native `test/tls_trust`.

[device_kit.py](device_kit.py) prepares a heavier sync test for a real reader. Use a test account and card, not your main library. The simulator and physical firmware do not necessarily use the same TLS implementation.

The [detailed test reference](https://github.com/Springwip/OrbitInk/blob/0ff18b60c19b5d8dc694f5247e804cfeb3e85d1d/test/integration/README.md) has the manual setup commands, CI troubleshooting, local Caddy setup and repeatability notes. Remember that `docker compose down -v` deletes the test database.
