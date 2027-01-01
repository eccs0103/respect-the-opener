# <img src="./assets/icon.svg" height="28" alt=""> Respect the Opener

A new window opens on the virtual desktop and screen of whoever opened it: a program, a script or you.

![On the left the window of a script covers your document, on the right it opens on desktop 2 and you keep typing](./assets/demonstration.gif)

## Installing

1. Install [Windhawk](https://windhawk.net/).
2. Copy the code of [`respect-the-opener.wh.cpp`](./respect-the-opener.wh.cpp).
3. In Windhawk choose **Create a new mod**, replace the example with the code and press **Compile Mod**.

There is nothing else to set up. Turning the mod off brings back how Windows works.

## Using

| Who opens it                                                    | Where it opens                               |
| --------------------------------------------------------------- | -------------------------------------------- |
| A script or a program on desktop 2                              | On desktop 2. Your typing stays where it is. |
| You click a link on desktop 3, the browser is only on desktop 2 | In a new browser window on desktop 3         |
| A program on your left screen                                   | On the left screen                           |
| You, from the taskbar, the Start menu or the desktop            | In front of you, as before                   |

## Settings

Some programs open a new tab in a window they already have, also when that window is on another desktop. Only the program itself can open a new window instead, so the mod starts it with the program's own option for that.

| Program       | Option         |
| ------------- | -------------- |
| `msedge.exe`  | `--new-window` |
| `chrome.exe`  | `--new-window` |
| `brave.exe`   | `--new-window` |
| `vivaldi.exe` | `--new-window` |
| `opera.exe`   | `--new-window` |
| `Code.exe`    | `--new-window` |

Add your own programs in the settings if they have such an option. Firefox needs none: it skips its windows on other desktops by itself, [as Mozilla describes](https://github.com/mozilla-firefox/firefox/blob/main/browser/docs/BrowserWindowTracker.md). This was not tested here.

## Limits

- Apps from the Microsoft Store are started by Windows itself. A few programs ask for one in a way the mod does not see, and then the app opens as before.
- One program can have windows on both desktops. When its window on the other desktop opens something by itself while you use the one in front of you, the new window opens in front of you. Terminals are not affected.

## Developing

Windhawk brings the compiler, so nothing else is needed. This builds the mod with all warnings on and runs the tests:

```powershell
pwsh tests/run.ps1
```

The tests open small windows for a few seconds, some of them in front of you. They need a second virtual desktop.

To try the installed mod on real programs, close your browser and run this. For about a minute it opens Edge, a folder, Calculator and Paint, and it closes only the windows it opened:

```powershell
pwsh tests/run.ps1 -Real
```

What the mod promises and why: [product vision](./docs/product/README.md).

## More

- [Change log](./CHANGELOG.md)
- License: [Apache-2.0](./LICENSE)
- The icon is from [Font Awesome Free](https://fontawesome.com), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), recoloured.
