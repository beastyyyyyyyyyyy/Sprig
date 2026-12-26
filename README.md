# Sprig

A small, always-on-top Windows study timer. Start a focus session, plan exams and track study time by subject. One portable executable for Windows 10 and 11 x64.

[Download Sprig.exe](https://github.com/beastyyyyyyyyyyy/Sprig/releases/latest/download/Sprig.exe) · [Releases and checksums](https://github.com/beastyyyyyyyyyyy/Sprig/releases)

<img src="docs/timer.png" width="146" alt="Compact Sprig timer at 25 minutes">

Open **Sprig.exe** and press play. Click the time to choose a subject, drag to reposition, or right-click for settings. The plant icon in the notification area hides or restores the widget. It opens paused. Opening at Windows sign-in is optional.

![A sample weekly study chart, subject breakdown and exam calendar](docs/report.png)

## Startup, Start menu and celebrations

Right-click the timer or tray icon and select **Startup & effects**.

- **Open at sign-in** puts a Sprig shortcut in your Windows Startup folder. Sprig opens paused when you sign in. Other Windows accounts are unaffected.
- **Start menu shortcut** adds Sprig to your personal Start menu. Search Start for **Sprig**, right-click it, then choose **Pin to Start**. Keep the executable in place. If you move it, switch the shortcuts off and back on from the new copy.
- **Confetti on finish** shows a brief burst of paper when a focus interval or countdown finishes, including while the widget is hidden. The animation lets clicks through and releases its window and drawing buffer after about 1.6 seconds. Low power mode uses fewer particles and frames.
- **Yay! sound** plays a short cheer on completion. With the cheer off, the interval chime takes over if enabled. Breaks only use the interval chime. For silence, switch both sounds off.
- **Preview celebration** shows the animation and plays the cheer if enabled. Previewing does not alter the timer. Skipping or manually ending a session does not trigger a celebration.

The shortcuts are optional and point to the copy of Sprig you used to create them. Turning either switch off removes only its Sprig shortcut. Sprig can also create the two links individually with `Sprig.exe --add-to-start` and `Sprig.exe --enable-startup`.

<img src="docs/options.png" width="278" alt="Startup and celebration switches">

## Low power mode

Right-click the widget and turn on **Low power mode**. The widget shows minutes rounded up, then switches to seconds for the last minute. Open the menu for the exact time at any point. Timing uses a monotonic deadline. With the planner and menu closed, hiding the timer lets it sleep between history checkpoints and interval changes.

<details>
<summary>Quick menu</summary>

![Sprig quick menu](docs/menu.png)

</details>

## Planner shortcuts

| Shortcut | Action |
| --- | --- |
| Ctrl + 1, 2 or 3 | Open Session, Day report or Exams & plans |
| Tab or Shift + Tab | Move between text fields |
| Enter | Start a session, log time or save a plan |
| Ctrl + Enter | Save while editing multiline notes |
| Esc | Close the planner |

Select a bar in the weekly chart to see that day's subjects. The chart covers Monday through Sunday. The totals include only focus time.

## Study planner

Click the digits to open your planner. Drag them to move the widget. Right-click the widget or the plant icon in the notification area to open the quick menu.

1. **Start study session** opens the subject and minutes fields. Type a subject or choose a suggestion. The minutes apply to focus intervals in that session. Your usual preset returns when you end the session.
2. **End study session** saves elapsed focus time and returns to a fresh timer. You can now pick your next subject. Playing directly from the widget records time under General.
3. **End day & see totals** stops the session and shows your local daily totals. You can continue studying later and the report will update.
4. **Day report** lets you pick a date and add minutes manually. Select a subject row to change the name or replace the total in whole minutes. Finish the current session before editing its subject total. Clear deselects the row. Delete removes the selected subject’s time for that day.
5. **Exams & plans** lets you select a date and add an exam or study block with optional 24-hour time and notes. Use separate study blocks to schedule revision leading up to an exam. Select an entry below the calendar to edit, reschedule, delete or start a saved block. The list starts on the selected date. Click Today to see upcoming items. Starting a block is manual. Calendar entries do not trigger alarms.

Focus time includes active countdowns and excludes pauses and breaks. Sessions crossing midnight count toward each local day. Sprig pauses when Windows sends a suspend notification. History is saved at transitions, on exit and approximately every 30 seconds during focus. The history file is %LOCALAPPDATA%\SprigTimer\study.dat. Close Sprig before backing it up. The data stays on this PC.

## Timer controls

- Click play to start or resume. Click pause to stop the clock temporarily.
- Drag the digits to move the widget. Right-click and choose Move to top right to return to the primary screen.
- Click the plant icon in the Windows notification area to hide or reveal the widget. Look under the up arrow if Windows hides the icon. The timer continues while hidden.
- Right-click the widget or tray icon to reset, skip, change view, configure a study plan or exit. Hover over the tray icon to see the current phase and time.
- In Timer settings & presets, choose 30%, 55%, 75% or 100% background opacity. Lower values let more of the desktop show through. The digits stay bright. Compact view is on by default.
- Click a number and type a replacement, or use plus and minus. Save settings to apply. Changing durations resets the current set. Changing appearance or sound keeps the time.
- Exit Sprig ends the session. Preferences and placement are saved locally in %LOCALAPPDATA%\SprigTimer\settings.ini.

## Study plans

| Plan | Focus | Short break | Long break | Rounds per set |
| --- | --- | --- | --- | --- |
| Pomodoro | 25 min | 5 min | 15 min | 4 |
| Deep work | 50 min | 10 min | 30 min | 3 |
| 52 / 17 | 52 min | 17 min | 30 min | 3 |

The long break replaces the short break after the final round. The ring shows time remaining. Mint indicates focus and peach indicates a break or a finished countdown. By default breaks start automatically and focus sessions wait for play. Windows controls whether desktop notifications appear.

Adjust each duration from 1 to 180 minutes and rounds from 1 to 8. Select Timer for a single countdown. Reset interval returns to the beginning of the current phase. Restart set returns to round one.

## Build from source

Use an x64 Visual Studio 2022 developer command prompt with the MSVC C++ tools and Windows SDK. Run build.cmd. The script can also initialize the default Visual Studio 2022 Build Tools environment. No packages are needed.

Run build.cmd test to verify the timer state machine, controls and alpha channel and create a test icon and preview files. Run Check.exe gui afterward for a brief desktop test using a separate settings file. This test requires an interactive desktop with Explorer running.

The bundled Yay! cheer was generated with OpenAI Sound and converted to mono PCM for offline playback.

## Performance checks

Sprig uses native C++ and Win32. It caches the compact clock’s digit masks and drawing surface. It loads GDI+ when a larger view needs it. The clock uses CPU drawing and the Windows desktop compositor displays the result. There is no continuous rendering loop.

These are observations from consecutive benchmark runs on one Windows machine at 100% display scale. Values vary by device, OS and workload.

| Measurement | 2.0 | 2.1 |
| --- | ---: | ---: |
| Running compact timer, private memory | 2,788 KiB | 1,804 KiB |
| Running compact timer, working set | 17,744 KiB | 11,900 KiB |
| CPU cycles for 400 compact repaints | 720 million | 42 million |
| CPU cycles for 40 ticks with the planner open | 2,911 million | 142 million |
| Countdown timer messages in five seconds hidden | 5 | 0 |
| Private memory with planner open | 3,436 KiB | 3,304 KiB |

The repaint loops measure CPU work on a fixed task. They do not measure overall CPU or GPU utilization. Run `build.cmd bench` and then `Bench.exe` to measure the current version on an interactive desktop. Benchmark files are separate from your study history.
