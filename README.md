# Digital Stopwatch, Multi-Alarm & Time-Budget System

A modular, terminal-based time management application written in **C (C11)** for Linux/POSIX systems. It combines a precision stopwatch, a multi-alarm manager, and an activity time-budget tracker in one application.

The project uses **POSIX signals** to schedule alarms and budget notifications efficiently, while supporting persistent file storage, session management, CSV export, activity logging, and graceful shutdown.

---

## Table of Contents

- [Overview](#overview)
- [Features](#features)
  - [Digital Stopwatch](#1-digital-stopwatch)
  - [Multi-Alarm Manager](#2-multi-alarm-manager)
  - [Activity Time-Budget Tracker](#3-activity-time-budget-tracker)
  - [Session Management and File Handling](#4-session-management-and-file-handling)
  - [Logging and Graceful Shutdown](#5-logging-and-graceful-shutdown)
- [Technology Stack](#technology-stack)
- [Getting Started](#getting-started)
- [Build and Run](#build-and-run)
- [Project Structure](#project-structure)
- [Data Storage](#data-storage)
- [Technical Design](#technical-design)
- [Testing](#testing)
- [Contributors](#contributors)
- [Academic Context](#academic-context)

---

## Overview

This application brings together three useful time-management tools:

| Component | Description |
|---|---|
| Stopwatch | Tracks elapsed time, records laps, and provides lap statistics. |
| Alarm Manager | Manages multiple alarms and automatically schedules the next upcoming alarm. |
| Time-Budget Tracker | Tracks time spent on activities against configurable time limits. |

The application is controlled through an interactive terminal interface. Its event loop coordinates keyboard input, timer events, and shutdown requests.

## Features

### 1. Digital Stopwatch

- Start, pause, resume, and reset the stopwatch.
- Display elapsed time in hours, minutes, seconds, and milliseconds.
- Record up to **500 laps** in a session.
- View lap history with split and total times.
- Undo the most recently recorded lap.
- Calculate fastest, slowest, and average lap times.
- Compare a lap with the previous lap and indicate whether it was faster or slower.

### 2. Multi-Alarm Manager

- Create and manage up to **10 alarms**.
- Set alarm times in `HH:MM:SS` format.
- Add, delete, enable, and disable alarms.
- Automatically identify and schedule the next upcoming alarm.
- Display an alert banner and play a notification beep when an alarm rings.
- Automatically disable an alarm after it rings; it can be enabled again when needed.

### 3. Activity Time-Budget Tracker

Track time spent on activities against their allocated limits.

The default budgets are:

| Activity | Time Limit |
|---|---:|
| Coding | 60 minutes |
| Studying | 90 minutes |
| Exercise | 30 minutes |

Features include:

- Start, pause, and stop activity tracking.
- Warn when **80%** of an activity's allocated time has been used.
- Record when an activity exceeds its limit.
- Maintain daily usage information.
- Store budget configuration and usage between runs.

### 4. Session Management and File Handling

- Save named stopwatch sessions.
- Load previously saved sessions.
- Automatically save an `autosave` session on exit.
- Export lap records to CSV for spreadsheet analysis.
- Persist alarm configurations and time-budget information.
- Use temporary files followed by renaming for safer file updates.
- Validate stored records and skip malformed lines.
- Ask for confirmation before overwriting existing session files.

### 5. Logging and Graceful Shutdown

- Maintain timestamped `INFO`, `WARNING`, and `ERROR` log entries.
- Record important application events and errors.
- Maintain a session log containing shutdown information.
- Handle `SIGINT` and `SIGTERM` to support controlled shutdown.
- Save application data and restore terminal settings when exiting.

---

## Technology Stack

| Technology | Usage |
|---|---|
| C (C11) | Core application |
| Linux / POSIX | Target operating environment |
| POSIX Signals | Alarm events, budget notifications, and shutdown handling |
| `clock_gettime()` | High-resolution time measurement |
| `setitimer()` | Shared timer scheduling |
| `sigaction()` | Signal handler registration |
| `pselect()` | Coordinating keyboard input and pending signals |
| `termios` | Terminal input handling |
| GNU Make | Build automation |

---

## Getting Started

### Prerequisites

You need:

- A Linux environment (Ubuntu recommended).
- GCC.
- GNU Make.

On Ubuntu, install the build tools with:

```bash
sudo apt update
sudo apt install build-essential
```

### Clone the Repository

```bash
git clone https://github.com/kushagrainprod/Digital-Stopwatch-Multi-Alarm-Time-Budget-System-with-POSIX-Signals.git
```

Navigate to the repository:

```bash
cd Digital-Stopwatch-Multi-Alarm-Time-Budget-System-with-POSIX-Signals
```

---

## Build and Run

The application source and Makefile are located in the `12_code` directory.

### 1. Enter the source directory

```bash
cd 12_code
```

### 2. Compile

```bash
make
```

This builds the executable:

```text
ic103_time_manager
```

### 3. Run

```bash
./ic103_time_manager
```

Once the application starts, press **`h`** to display the in-application help screen and available keyboard shortcuts.

### 4. Clean generated build files

```bash
make clean
```

---

## Project Structure

The application is divided into modules, each responsible for a specific part of the system.

| Module | Files | Responsibility |
|---|---|---|
| Stopwatch | `stopwatch.c`, `stopwatch.h` | Timekeeping, lap recording, and lap statistics |
| Alarm Manager | `alarm.c`, `alarm.h` | Alarm creation, management, and scheduling |
| POSIX Signals | `signals.c`, `signals.h` | Signal handling and shared timer |
| Time Budget | `budget.c`, `budget.h` | Activity tracking, limits, and usage records |
| File Manager | `file_manager.c`, `file_manager.h` | Saving, loading, and CSV export |
| User Interface | `ui.c`, `ui.h` | Terminal screens, keyboard input, and alerts |
| Logger | `logger.c`, `logger.h` | Centralized application logging |
| Application Coordinator | `app.c`, `app.h` | Event coordination and shutdown |
| Entry Point | `main.c` | Program initialization |
| Build Configuration | `Makefile` | Compilation and cleanup targets |

---

## Data Storage

The application creates and maintains its data and log directories during execution.

```text
12_code/
├── data/
│   ├── alarms.dat
│   ├── budgets.cfg
│   ├── budget_usage.txt
│   ├── sessions/
│   │   └── <session-name>.txt
│   └── <session-name>_laps.csv
│
├── logs/
│   ├── system_activity.log
│   └── session.log
│
└── ...
```

### Data File Details

| File | Purpose |
|---|---|
| `data/alarms.dat` | Stores alarm IDs, times, and enabled status. |
| `data/budgets.cfg` | Stores activity names, time limits, and warning percentages. |
| `data/budget_usage.txt` | Stores daily activity usage and warning/exceeded status. |
| `data/sessions/` | Stores saved stopwatch sessions. |
| `data/<name>_laps.csv` | Stores exported lap data in CSV format. |
| `logs/system_activity.log` | Stores timestamped application events. |
| `logs/session.log` | Stores the shutdown summary. |

Data files use the version identifier `#IC103 v1`. Invalid records are skipped and counted rather than being blindly trusted. Session names are restricted to letters, digits, and underscores, with a maximum length of 24 characters.

---

## Technical Design

### Signal Handling

The application uses POSIX signals instead of continuously checking whether an alarm or budget event is due.

- `SIGALRM` is used for scheduled alarm and time-budget events.
- `SIGINT` handles a Ctrl+C shutdown request.
- `SIGTERM` supports controlled termination.

Signal handlers are deliberately kept minimal: they only set flags. Printing, logging, and file operations are performed later in the normal program flow.

### Event Coordination

The application uses `pselect()` to coordinate keyboard input and signal events in a single event loop. Signal masking around this operation helps avoid the lost-wakeup gap that can occur when waiting for input and signals separately.

### Safe File Updates

For important data files, the application writes to a temporary file first and then renames it over the original file. This reduces the risk of leaving a partially written data file if an update is interrupted.

### Time Measurement

The stopwatch uses a monotonic clock for elapsed-time measurement, so changes to the system's wall clock do not affect stopwatch timing.

---

## Testing

The application was built and tested in a Linux terminal environment.

The final project report records checks for:

- Stopwatch operation and lap recording.
- Lap comparison and fastest, slowest, and average lap statistics.
- Alarm notification and automatic disabling after ringing.
- Activity time-budget tracking.
- Session saving, loading, and CSV export.
- Help screen and confirmation prompts.
- Graceful shutdown and persistent data handling.

The project was compiled with strict warning flags:

```bash
-std=c11 -Wall -Wextra -Werror
```

The reported clean build completed without compiler warnings.

---

## Contributors

**Group 12 — IC-103 C Programming Lab Project**

Developed collaboratively by a team of 10 students at **Dhirubhai Ambani University (DA-IICT)**.

| Contributor | Primary Responsibility |
|---|---|
| Kushagra Goyal | File Manager and Time Budget |
| Mann Manoj Dhokia | Stopwatch |
| Rakshit Jethva | Stopwatch |
| Ujjval Shah | Alarm Manager |
| Yashvi Sanjaykumar Patel | Alarm Manager |
| Yash Ketanbhai Solanki | POSIX Signals |
| Bhavya Pansuriya | POSIX Signals |
| Maharshi Parmar | User Interface |
| Meet Panaliya | Logging and Integration |
| Bhumil Tarpada | Logging and Integration |

---

## Academic Context

- **Course:** IC-103 — C Programming Lab
- **Institution:** Dhirubhai Ambani University (DA-IICT)
- **Project:** Digital Stopwatch, Multi-Alarm & Time-Budget System with POSIX Signals
- **Language:** C (C11)
- **Platform:** Linux / POSIX

---

## License

This project was developed as part of an academic programming lab assignment. Please contact the contributors before reusing or redistributing the project.

---

<p align="center">
  Built with C, POSIX signals, and teamwork.
</p>
