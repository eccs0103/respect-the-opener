// "run" tries the code of the mod on windows of this program, without Windhawk.
// "real" tries the installed mod on Edge, a folder, Calculator and Paint.
#include <windows.h>
#include <shlwapi.h>

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <functional>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

// The settings of the mod: one program, reuser.exe, with the option --new-window.
class Settings
{
public:
	static PCWSTR Get(PCWSTR name, ...)
	{
		va_list list;
		va_start(list, name);
		int index = va_arg(list, int);
		va_end(list);
		if (index > 0) return L"";
		return wcsstr(name, L"option") != nullptr ? L"--new-window" : L"reuser.exe";
	}

	static void Free(PCWSTR)
	{
	}
};

// The browser of Windows is reuser.exe too.
class Browser
{
public:
	static HRESULT WINAPI Query(ASSOCF flags, ASSOCSTR kind, LPCWSTR scheme, LPCWSTR verb, LPWSTR text, DWORD* size)
	{
		if (wcscmp(scheme, L"https") != 0) return AssocQueryStringW(flags, kind, scheme, verb, text, size);
		wcscpy_s(text, *size, kind == ASSOCSTR_COMMAND ? L"\"C:\\My browser\\reuser.exe\" --single-argument %1" : L"C:\\My browser\\reuser.exe");
		return S_OK;
	}
};

#define AssocQueryStringW Browser::Query
#define Wh_GetStringSetting Settings::Get
#define Wh_FreeStringSetting Settings::Free
#define private public
#include "../respect-the-opener.wh.cpp"
#undef private

class Clock
{
public:
	static double Now()
	{
		return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
	}

	// Waits like a real program: its windows keep answering.
	static void Wait(double time, const std::function<void()>& look = [] {})
	{
		double end = Now() + time;
		MSG message;
		do
		{
			while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&message);
			look();
			Sleep(1);
		}
		while (Now() < end);
	}
};

class Report
{
public:
	static void Check(const std::string& name, bool good)
	{
		std::cout << (good ? "pass  " : "FAIL  ") << name << std::endl;
		failed += !good;
		step = Clock::Now();
	}

	static int Finish()
	{
		std::cout << "failed: " << failed << std::endl;
		return failed == 0 ? 0 : 1;
	}

	// A check that hangs ends the program instead of waiting forever.
	static void Watch()
	{
		step = Clock::Now();
		std::thread([]
		{
			while (Clock::Now() - step < 8000) Sleep(500);
			std::cout << "FAIL  the check after the last one hangs" << std::endl;
			ExitProcess(2);
		}).detach();
	}

private:
	inline static int failed = 0;
	inline static std::atomic<double> step = 0;
};

// The desktop you are viewing and another one.
class Desks
{
public:
	static GUID Viewed()
	{
		GUID desktop = {};
		DWORD size = sizeof(desktop);
		RegGetValueW(HKEY_CURRENT_USER, PLACE, L"CurrentVirtualDesktop", RRF_RT_REG_BINARY, nullptr, &desktop, &size);
		return desktop;
	}

	static std::optional<GUID> Other()
	{
		GUID list[64] = {};
		DWORD size = sizeof(list);
		RegGetValueW(HKEY_CURRENT_USER, PLACE, L"VirtualDesktopIDs", RRF_RT_REG_BINARY, nullptr, list, &size);
		GUID viewed = Viewed();
		for (DWORD index = 0; index < size / sizeof(GUID); index++) if (list[index] != viewed) return list[index];
		return std::nullopt;
	}

	static void Send(HWND window, const GUID& desktop)
	{
		Desktops().manager->MoveWindowToDesktop(window, desktop);
	}

private:
	static constexpr const wchar_t* PLACE = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\VirtualDesktops";
};

// A window of this program. It is shown without becoming active.
class Sample
{
public:
	static constexpr const wchar_t* CLASS = L"OpenerTest";

	static void Register(const wchar_t* name)
	{
		WNDCLASSW type = {};
		type.lpfnWndProc = DefWindowProcW;
		type.hInstance = GetModuleHandleW(nullptr);
		type.lpszClassName = name;
		RegisterClassW(&type);
	}

	static HWND Make(const wchar_t* title, int x = 200, int y = 200)
	{
		return CreateWindowExW(0, CLASS, title, WS_OVERLAPPEDWINDOW, x, y, 300, 150, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
	}

	// A window without a title does not count as another window of its program.
	static HWND Show(const wchar_t* title, bool away, int x = 50, int y = 50)
	{
		HWND window = Make(title, x, y);
		if (away) Desks::Send(window, *Desks::Other());
		ShowWindow(window, SW_SHOWNOACTIVATE);
		Clock::Wait(150);
		return window;
	}

	static bool IsSeen(HWND window)
	{
		DWORD cloak = 0;
		DwmGetWindowAttribute(window, DWMWA_CLOAKED, &cloak, sizeof(cloak));
		return IsWindowVisible(window) && cloak == 0;
	}
};

// Another program that runs while a check needs it.
class Child
{
public:
	Child(std::wstring command, DWORD flags)
	{
		STARTUPINFOW start = {};
		start.cb = sizeof(start);
		started = CreateProcessW(nullptr, command.data(), nullptr, nullptr, FALSE, flags, nullptr, nullptr, &start, &process);
	}

	Child(const Child&) = delete;
	Child& operator=(const Child&) = delete;

	~Child()
	{
		if (!started) return;
		CloseHandle(process.hThread);
		CloseHandle(process.hProcess);
	}

	int Finish() const
	{
		DWORD code = STILL_ACTIVE;
		for (double end = Clock::Now() + 5000; started && Clock::Now() < end && WaitForSingleObject(process.hProcess, 0) != WAIT_OBJECT_0;) Clock::Wait(5);
		if (started) GetExitCodeProcess(process.hProcess, &code);
		return static_cast<int>(code);
	}

	void Kill() const
	{
		TerminateProcess(process.hProcess, 0);
		WaitForSingleObject(process.hProcess, 2000);
	}

private:
	PROCESS_INFORMATION process = {};
	bool started = false;
};

class Tests
{
public:
	static int Run(const std::wstring& self)
	{
		Report::Watch();
		Sample::Register(Sample::CLASS);
		Prepare();
		HWND active = GetForegroundWindow();
		Places();
		HWND home = Sample::Show(L"", true), shy = Sample::Make(L"", 0, 0);
		Openers(home, shy);
		Stores(home);
		Notes(home, shy);
		Returns(home);
		Threads();
		Waiting();
		Together();
		Children(self);
		DestroyWindow(home);
		DestroyWindow(shy);
		Keeper::Stop();
		Report::Check("a program ends normally while a window is still being placed", Child(Quote(self) + L" end --type=test", CREATE_NO_WINDOW).Finish() == ENDED);
		Report::Check("your window is still active", GetForegroundWindow() == active);
		return Report::Finish();
	}

	// Roles of a second copy of this program.
	static std::optional<int> Play(const std::wstring& role, const std::wstring& self, bool away)
	{
		if (role == L"who") return static_cast<int>(HandleToULong(Find().value_or(nullptr)));
		if (role == L"chain") return Child(L"cmd.exe /c \"" + Quote(self) + L" who --type=test\"", CREATE_NO_WINDOW).Finish();
		if (role == L"end")
		{
			Prepare();
			Keeper::Host(GetDesktopWindow(), [] { return TRUE; });
			return ENDED;
		}
		if (role != L"host" && role != L"app") return std::nullopt;
		Sample::Register(Sample::CLASS);
		HWND window = Sample::Show(L"Host", away, 300, 300);
		if (role == L"app") Name(window, L"www.example.com-1A2B3C4D_abcdefghjkmnp!App");
		Clock::Wait(20000);
		return 0;
	}

private:
	static constexpr int ENDED = 7;

	static std::wstring Quote(const std::wstring& path)
	{
		return L"\"" + path + L"\"";
	}

	static void Prepare()
	{
		Keeper::showOriginal = ShowWindow;
		Keeper::laterOriginal = ShowWindowAsync;
		Keeper::positionOriginal = SetWindowPos;
		Keeper::placeOriginal = SetWindowPlacement;
		Keeper::wideOriginal = CreateWindowExW;
		Keeper::narrowOriginal = CreateWindowExA;
		Keeper::focusOriginal = SetFocus;
		Keeper::activateOriginal = SetActiveWindow;
		Keeper::foregroundOriginal = SetForegroundWindow;
		Keeper::executeOriginal = [](SHELLEXECUTEINFOW*) -> BOOL { return TRUE; };
	}

	static std::optional<HWND> Find()
	{
		std::vector<DWORD> line = Programs().Line();
		line.erase(line.begin());
		return Opener::Find(line, Console::IsInherited() ? GetConsoleWindow() : nullptr);
	}

	static BOOL CALLBACK Collect(HMONITOR screen, HDC, LPRECT, LPARAM state)
	{
		reinterpret_cast<std::vector<HMONITOR>*>(state)->push_back(screen);
		return TRUE;
	}

	static WINDOWPLACEMENT Placement(HWND window, UINT command)
	{
		WINDOWPLACEMENT placement = {};
		placement.length = sizeof(placement);
		GetWindowPlacement(window, &placement);
		placement.showCmd = command;
		return placement;
	}

	// Every way a program can show a window, for an opener on each screen, here and on another desktop.
	static void Places()
	{
		struct Way
		{
			const char* name;
			std::function<HWND()> open;
		};
		auto shown = [](const std::function<void(HWND window)>& show)
		{
			return [show]
			{
				HWND window = Sample::Make(L"Test");
				show(window);
				return window;
			};
		};
		const std::vector<Way> ways = {
			{ "shown", shown([](HWND window) { Keeper::Show(window, SW_SHOWNORMAL); }) },
			{ "maximized", shown([](HWND window) { Keeper::Show(window, SW_SHOWMAXIMIZED); }) },
			{ "position", shown([](HWND window) { Keeper::Position(window, HWND_TOP, 100, 100, 320, 160, SWP_SHOWWINDOW); }) },
			{ "placement", shown([](HWND window) { WINDOWPLACEMENT place = Placement(window, SW_SHOWNORMAL); Keeper::Place(window, &place); }) },
			{ "placement maximized", shown([](HWND window) { WINDOWPLACEMENT place = Placement(window, SW_SHOWMAXIMIZED); Keeper::Place(window, &place); }) },
			{ "later", shown([](HWND window) { Keeper::ShowLater(window, SW_SHOW); }) },
			{ "created visible", [] { return Keeper::CreateWide(0, Sample::CLASS, L"Test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 200, 200, 300, 150, nullptr, nullptr, nullptr, nullptr); } },
		};
		std::vector<HMONITOR> screens;
		EnumDisplayMonitors(nullptr, nullptr, Collect, reinterpret_cast<LPARAM>(&screens));
		for (bool away : { true, false }) for (size_t screen = 0; screen < screens.size(); screen++)
		{
			MONITORINFO area = {};
			area.cbSize = sizeof(area);
			GetMonitorInfoW(screens[screen], &area);
			HWND home = Sample::Show(L"", away, area.rcWork.left + 50, area.rcWork.top + 50);
			for (const Way& way : ways)
			{
				Launch::opener = home;
				Launch::opened = false;
				HWND window = way.open();
				bool intruded = false;
				Clock::Wait(250, [window, away, &intruded] { intruded |= away && (Sample::IsSeen(window) || GetForegroundWindow() == window); });
				bool good = IsWindowVisible(window) && Window::IsAway(window) == away && MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST) == screens[screen];
				Report::Check(std::string("opener ") + (away ? "elsewhere" : "here") + ", screen " + std::to_string(screen + 1) + ", " + way.name, good && !intruded);
				if (away) Report::Check(std::string("opener elsewhere, screen ") + std::to_string(screen + 1) + ", " + way.name + ": your typing still goes to a window", GetForegroundWindow() != nullptr);
				DestroyWindow(window);
				Clock::Wait(20);
			}
			DestroyWindow(home);
			Clock::Wait(50);
		}
	}

	static void Openers(HWND home, HWND shy)
	{
		Opener::Pass(nullptr);
		Launch::opened = true;
		Launch::opener = nullptr;
		Note::Leave(shy, home);
		HWND taken = Launch::Take({ GetCurrentProcessId() });
		Report::Check("a copy started by Windows takes the waiting note once", taken == home && Launch::Take({ GetCurrentProcessId() }) == nullptr);
		Report::Check("a program started by a service has no known opener", !Opener::Find({}, nullptr).has_value());
	}

	// The program that asks for a Store app leaves a note, and the shared frame reads it.
	static void Stores(HWND home)
	{
		const std::wstring family = L"Microsoft.WindowsCalculator_8wekyb3d8bbwe";
		Report::Check("a link names its Store app", Store::Target(L"ms-calculator:") == L"." + family && Store::Target(L"shell:appsfolder\\A_b!App") == L".A_b");
		Report::Check("ordinary programs leave no note", Store::Target(L"C:\\x\\a.exe").empty() && Store::Target(L"https://example.com/").empty() && Store::Target(nullptr).empty() && Store::Own().empty());
		Store::framing = true;
		GUID viewed = Desks::Viewed();
		SHELLEXECUTEINFOW request = {};
		request.cbSize = sizeof(request);
		request.lpFile = L"ms-calculator:";
		for (bool named : { false, true }) for (bool away : { true, false })
		{
			Opener::Pass(home);
			if (away) Keeper::Execute(&request);
			else Store::Leave(request.lpFile, [] { return static_cast<HWND>(nullptr); });
			HWND frame = Sample::Make(L"Frame");
			if (named) Name(frame, family + L"!App");
			Keeper::Show(frame, SW_SHOWNOACTIVATE);
			Clock::Wait(40);
			bool seen = false;
			// Windows puts the frame on the viewed desktop again, twice.
			for (int round = 0; away && round < 2; round++)
			{
				Desks::Send(frame, viewed);
				Clock::Wait(250, [frame, &seen] { seen |= Sample::IsSeen(frame); });
			}
			const std::string name = std::string("a Store app asked for ") + (away ? "elsewhere" : "here") + ", its frame " + (named ? "says which app" : "does not say which app yet");
			Report::Check(name, Window::IsAway(frame) == away);
			Report::Check(name + ": never seen on the way", !seen);
			Report::Check(name + ": its note is used once", !Store::Read(frame).has_value());
			DestroyWindow(frame);
		}
		Store::framing = false;
		Opener::Pass(nullptr);
	}

	static void Name(HWND window, std::wstring id)
	{
		IPropertyStore* store = nullptr;
		if (FAILED(SHGetPropertyStoreForWindow(window, IID_PPV_ARGS(&store)))) return;
		PROPVARIANT value = {};
		value.vt = VT_LPWSTR;
		value.pwszVal = id.data();
		store->SetValue(PKEY_AppUserModel_ID, value);
		store->Release();
	}

	static HWND Open(const wchar_t* title, int command)
	{
		HWND window = Sample::Make(title);
		Keeper::Show(window, command);
		Clock::Wait(100);
		return window;
	}

	static void Notes(HWND home, HWND shy)
	{
		Note::Leave(shy, home);
		HWND first = Open(L"Test", SW_SHOW);
		Report::Check("a request handed to a running program opens beside its opener", Window::IsAway(first));
		Report::Check("the note is used once", !Note::Has(shy));
		HWND second = Open(L"Test 2", SW_SHOWNOACTIVATE);
		Report::Check("a later window of a program elsewhere stays with it", Window::IsAway(second));
		DestroyWindow(second);
		Note::Leave(shy, nullptr);
		HWND third = Open(L"Test 3", SW_SHOWNOACTIVATE);
		Report::Check("you start it from the taskbar: opens here though its other window is elsewhere", !Window::IsAway(third));
		DestroyWindow(third);
		DestroyWindow(first);
	}

	// A window that was open before is shown again, when the program runs for long and while it still starts.
	static void Returns(HWND home)
	{
		const ULONGLONG begin = Launch::begin;
		for (bool starting : { false, true })
		{
			Launch::begin = starting ? GetTickCount64() : GetTickCount64() - 3600000;
			Launch::opener = home;
			Launch::opened = true;
			HWND window = Open(L"", SW_SHOWNOACTIVATE);
			Report::Check(std::string(starting ? "a starting program" : "a program that runs for long") + " opens a window beside its opener", Window::IsAway(window));
			ShowWindow(window, SW_HIDE);
			Report::Check(starting ? "it hides and shows the window while it starts: the window stays there" : "you call the window back from the tray: it comes to you", Launch::Home(window) == (starting ? home : nullptr));
			DestroyWindow(window);
		}
		Launch::begin = begin;
		HWND other = Window::List([](HWND window) { return Window::Process(window) != GetCurrentProcessId() && !IsWindowVisible(window) && Window::IsOwn(window); }).front();
		Report::Check("a hidden window of another program is not placed", !Keeper::IsOpening(other));
		Keeper::consoling = true;
		Report::Check("a console window is placed, though it names the program inside it", Keeper::IsOpening(other));
		Keeper::consoling = false;
	}

	static void Threads()
	{
		for (int round = 0; round < 3; round++)
		{
			Keeper::Follow([] {});
			Clock::Wait(50);
		}
		Report::Check("finished threads do not pile up", Keeper::decisions.size() == 1);
		HMODULE module = nullptr;
		GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(Keeper::Inner(L"kernelbase.dll", "CreateProcessAsUserW", CreateProcessAsUserW)), &module);
		Report::Check("a program start is seen where every way of starting ends", module == GetModuleHandleW(L"kernelbase.dll"));
	}

	// Windows on several threads share what the mod knows about the program.
	static void Together()
	{
		Launch::told = Window::List([](HWND window) { return Window::Process(window) == GetCurrentProcessId(); });
		std::vector<std::thread> threads;
		for (int thread = 0; thread < 8; thread++) threads.emplace_back([]
		{
			HWND window = CreateWindowExW(WS_EX_TOOLWINDOW, L"STATIC", L"", WS_POPUP, 0, 0, 10, 10, nullptr, nullptr, nullptr, nullptr);
			for (int round = 0; round < 50; round++)
			{
				Launch::opened = false;
				Launch::Finish(window);
			}
			DestroyWindow(window);
		});
		for (std::thread& thread : threads) thread.join();
		Report::Check("windows on several threads open at the same time", Launch::opened);
		Opener::Pass(nullptr);
		Report::Check("a normal program has normal rights", Explorer::Rights() == 0);
		wchar_t self[MAX_PATH] = {};
		GetModuleFileNameW(nullptr, self, ARRAYSIZE(self));
		HWND front = Sample::Show(L"A program that runs as administrator", false, 300, 300);
		Note::Leave(GetShellWindow(), front, L"." + Programs::Name());
		Report::Check("a browser that Explorer starts for an administrator finds who asked, once", Explorer::Take() == front && !Explorer::Take().has_value());
		Report::Check("Explorer starts a program for an administrator", Explorer::Start(self, L"chain --type=test", front));
		Explorer::Take();
		DestroyWindow(front);
	}

	// A program can open something on a second thread while the thread of its window waits, as Qt does. With any COM mode and a small stack.
	static void Waiting()
	{
		struct Job
		{
			std::function<void()> work;
			DWORD mode;
		};
		HWND window = Sample::Show(L"A program that waits", false, 300, 300);
		Keeper::executeOriginal = [](SHELLEXECUTEINFOW*) -> BOOL { return TRUE; };
		auto execute = [](LPCWSTR file) { SHELLEXECUTEINFOW request = {}; request.cbSize = sizeof(request); request.lpFile = file; Keeper::Execute(&request); };
		const std::vector<std::pair<std::string, std::function<void()>>> ways = {
			{ "opens a link", [&execute] { execute(L"https://example.com/"); } },
			{ "opens a link in quotes", [&execute] { execute(L"\"https://example.com/\""); } },
			{ "opens a Store app", [&execute] { execute(L"ms-settings:"); } },
			{ "opens a file", [&execute] { execute(L"C:\\page.html"); } },
			{ "starts a browser", [] { Request::Extend(nullptr, L"reuser.exe https://example.com/", 0, nullptr); } },
			{ "gets the mod while it runs", [] { Launch::Windows(); } } };
		for (const auto& [name, work] : ways)
		{
			bool good = true;
			for (DWORD mode : { static_cast<DWORD>(COINIT_APARTMENTTHREADED), static_cast<DWORD>(COINIT_MULTITHREADED), static_cast<DWORD>(MAXDWORD) })
			{
				Job job = { work, mode };
				HANDLE thread = CreateThread(nullptr, 65536, [](LPVOID state) -> DWORD
				{
					const Job& job = *static_cast<Job*>(state);
					if (job.mode != MAXDWORD) CoInitializeEx(nullptr, job.mode);
					job.work();
					if (job.mode != MAXDWORD) CoUninitialize();
					return 0;
				}, &job, STACK_SIZE_PARAM_IS_A_RESERVATION, nullptr);
				bool ended = WaitForSingleObject(thread, 2000) == WAIT_OBJECT_0;
				good = good && ended;
				while (!ended) { Clock::Wait(10); ended = WaitForSingleObject(thread, 0) == WAIT_OBJECT_0; }
				CloseHandle(thread);
			}
			Report::Check("a program whose window waits " + name + ": it does not freeze", good);
		}
		DestroyWindow(window);
	}

	enum class Answer
	{
		stays,
		extended,
		broken
	};

	static Answer Ask(const std::wstring& command, DWORD flags = 0, LPCVOID environment = nullptr)
	{
		std::wstring result = Request::Extend(nullptr, command.c_str(), flags, environment);
		if (result.empty()) return Answer::stays;
		return result.find(L"reuser.exe\" --new-window ") != std::wstring::npos && result.size() == command.size() + wcslen(L" --new-window") ? Answer::extended : Answer::broken;
	}

	inline static std::wstring asked;

	// What Windows is asked to open when a program opens this, as "file|parameters".
	static std::wstring Click(LPCWSTR file, LPCWSTR verb = nullptr, LPCWSTR parameters = nullptr)
	{
		asked.clear();
		Keeper::executeOriginal = [](SHELLEXECUTEINFOW* request) -> BOOL
		{
			asked += std::wstring(request->lpFile) + L"|" + (request->lpParameters != nullptr ? request->lpParameters : L"");
			request->hInstApp = reinterpret_cast<HINSTANCE>(42);
			return TRUE;
		};
		SHELLEXECUTEINFOW request = {};
		request.cbSize = sizeof(request);
		request.lpFile = file;
		request.lpVerb = verb;
		request.lpParameters = parameters;
		bool good = Keeper::Execute(&request) && request.lpFile == file && request.lpParameters == parameters && request.hInstApp == reinterpret_cast<HINSTANCE>(42);
		return good ? asked : L"broken";
	}

	// The environment of the new program is its parent's, or a list of its own in wide or narrow letters.
	static bool IsLeftAlone(const std::wstring& command)
	{
		SetEnvironmentVariableW(L"ELECTRON_RUN_AS_NODE", L"1");
		bool inherited = Ask(command) == Answer::stays, replaced = Ask(command, CREATE_UNICODE_ENVIRONMENT, L"A=1\0B=2\0") == Answer::extended;
		SetEnvironmentVariableW(L"ELECTRON_RUN_AS_NODE", nullptr);
		return inherited && replaced && Ask(command, CREATE_UNICODE_ENVIRONMENT, L"A=1\0ELECTRON_RUN_AS_NODE=1\0") == Answer::stays && Ask(command, 0, "A=1\0ELECTRON_RUN_AS_NODE=1\0") == Answer::stays && Ask(command, 0, "A=1\0") == Answer::extended;
	}

	// reuser.exe is a copy of this program, because the mod compares the names of programs.
	static void Children(const std::wstring& self)
	{
		const std::wstring copy = self.substr(0, self.rfind(L'\\') + 1) + L"reuser.exe", reuser = Quote(copy), folder = self.substr(0, self.rfind(L'\\') + 1) + L"twin", twin = folder + L"\\reuser.exe";
		CopyFileW(self.c_str(), copy.c_str(), FALSE);
		HWND front = Sample::Show(L"A program with a window", true, 300, 300);
		Opener::Pass(front);
		Report::Check("a script's child finds the passed opener", Child(Quote(self) + L" chain --type=test", CREATE_NO_WINDOW).Finish() == static_cast<int>(HandleToULong(front)));
		Opener::Pass(nullptr);
		Report::Check("no running copy: the command stays", Ask(reuser + L" https://example.com/") == Answer::stays);
		for (bool away : { true, false })
		{
			const std::string place = away ? "its window is elsewhere" : "its window is here";
			Child host(reuser + L" host " + (away ? L"away" : L"here") + L" --type=test", DETACHED_PROCESS);
			Clock::Wait(700);
			Desks::Send(front, Desks::Viewed());
			Clock::Wait(150);
			Opener::Pass(front);
			Report::Check(place + ", you click a link: " + (away ? "new window" : "a tab is fine"), Ask(reuser + L" --single-argument https://example.com/") == (away ? Answer::extended : Answer::stays));
			const std::wstring link = L"https://example.com/?a=%1&b=2", direct = L"C:\\My browser\\reuser.exe|--new-window --single-argument " + link;
			Report::Check(place + ", a program opens a link through Windows: " + (away ? "the browser is started directly" : "Windows does it"), Click(link.c_str()) == (away ? direct : link + L"|") && Click(link.c_str(), L"open") == (away ? direct : link + L"|"));
			const std::wstring quoted = Quote(link);
			Report::Check(place + ", Visual Studio Code opens a link, in quotes: " + (away ? "the browser is started directly" : "Windows does it"), Click(quoted.c_str(), L"open") == (away ? direct : quoted + L"|"));
			Report::Check(place + ", anything but a plain web link goes to Windows", Click(L"https://example.com/\" --option") == L"https://example.com/\" --option|" && Click(L"mailto:a@example.com") == L"mailto:a@example.com|" && Click(L"C:\\file.txt") == L"C:\\file.txt|" && Click(link.c_str(), L"runas") == link + L"|");
			if (away)
			{
				Child app(reuser + L" app here --type=test", DETACHED_PROCESS);
				Clock::Wait(700);
				Report::Check(place + ", only its web app is here: new window", Ask(reuser + L" https://example.com/") == Answer::extended);
				app.Kill();
				Clock::Wait(100);
			}
			CreateDirectoryW(folder.c_str(), nullptr);
			CopyFileW(copy.c_str(), twin.c_str(), FALSE);
			Report::Check(place + ", only another program with the same name runs: the command stays", Ask(Quote(twin) + L" https://example.com/") == Answer::stays && Request::Needed(twin).empty() && Request::Needed(copy).empty() != away);
			Report::Check(place + ", no link in the command: the command stays", Ask(reuser + L" --profile=x") == Answer::stays);
			Desks::Send(front, *Desks::Other());
			ShowWindow(front, SW_SHOWNOACTIVATE);
			Clock::Wait(150);
			Opener::Pass(front);
			Report::Check(place + ", a script elsewhere opens a link: new window", Ask(reuser + L" https://example.com/") == Answer::extended);
			Report::Check(place + ", it runs as Node.js: the command stays", IsLeftAlone(reuser + L" cli.js file.txt"));
			SetEnvironmentVariableW(L"ELECTRON_RUN_AS_NODE", L"1");
			Report::Check(place + ", a Node.js program elsewhere opens a link: new window", Ask(reuser + L" https://example.com/") == Answer::extended);
			SetEnvironmentVariableW(L"ELECTRON_RUN_AS_NODE", nullptr);
			host.Kill();
			Clock::Wait(100);
		}
		Opener::Pass(nullptr);
		Report::Check("a program that is not listed is left alone", Request::Extend(nullptr, L"notepad.exe file.txt", 0, nullptr).empty() && Request::Extend(L"C:\\x\\notepad.exe", nullptr, 0, nullptr).empty() && Request::Extend(nullptr, L"", 0, nullptr).empty());
		DestroyWindow(front);
	}
};

// The installed mod on real programs. Only windows that this test opened are counted and closed.
class Real
{
public:
	static int Run()
	{
		// The mod takes a window of this class for a console, and its owner for the terminal.
		Sample::Register(Console::CLASS);
		Sample::Register(Sample::CLASS);
		HWND here = Sample::Show(L"You click here", false, 100, 100), away = Sample::Show(L"Terminal of a script", true, 100, 100);
		CreateWindowExW(0, Console::CLASS, L"", WS_POPUP, 0, 0, 1, 1, away, nullptr, nullptr, nullptr);

		wchar_t temporary[MAX_PATH] = {}, programs[MAX_PATH] = {};
		GetTempPathW(ARRAYSIZE(temporary), temporary);
		GetEnvironmentVariableW(L"ProgramFiles(x86)", programs, ARRAYSIZE(programs));
		const std::wstring folder = temporary + std::wstring(FOLDER), edge = L"\"" + std::wstring(programs) + L"\\Microsoft\\Edge\\Application\\msedge.exe\" --single-argument ";
		CreateDirectoryW(folder.c_str(), nullptr);

		if (Window::List(IsEdge).empty()) Try("Edge", IsEdge, {
			{ "a script elsewhere opens a link", away, edge + L"https://example.com/", 6000, 0 },
			{ "you click a link", here, edge + L"https://www.iana.org/domains/reserved", 4500, 1 },
			{ "you click another link: a tab is fine", here, edge + L"https://www.iana.org/about", 4000, 1 },
			{ "the script opens another link", away, edge + L"https://example.com/", 4500, 1 } });
		else std::cout << "skip  Edge: close its windows to test it" << std::endl;
		Try("a folder", IsFolder, {
			{ "a script elsewhere opens it", away, L"explorer.exe \"" + folder + L"\"", 4000, 0 },
			{ "you open it", here, L"explorer.exe \"" + folder + L"\"", 4000, 1 } });
		Try("Calculator", IsCalculator, {
			{ "a program elsewhere opens it", away, L"calc.exe", 5000, 0 },
			{ "you open it", here, L"calc.exe", 5000, 1 } });
		Try("Paint", IsPaint, {
			{ "a script elsewhere opens it", away, L"cmd.exe /c start \"\" ms-paint:", 6000, 0 },
			{ "you open it", here, L"cmd.exe /c start \"\" ms-paint:", 6000, 1 } });

		RemoveDirectoryW(folder.c_str());
		DestroyWindow(away);
		DestroyWindow(here);
		return Report::Finish();
	}

private:
	struct Step
	{
		const char* name;
		HWND opener;
		std::wstring command;
		double time;
		// How many of its windows are in front of you afterwards.
		size_t here;
	};

	static constexpr const wchar_t* FOLDER = L"opener test folder";

	static std::wstring Path(HWND window)
	{
		HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, Window::Process(window));
		if (process == nullptr) return {};
		std::wstring path(32768, L'\0');
		DWORD size = static_cast<DWORD>(path.size());
		path.resize(QueryFullProcessImageNameW(process, 0, path.data(), &size) ? size : 0);
		CloseHandle(process);
		return path;
	}

	static bool IsMain(HWND window, const wchar_t* type)
	{
		wchar_t name[64] = {};
		GetClassNameW(window, name, ARRAYSIZE(name));
		return IsWindowVisible(window) && GetWindow(window, GW_OWNER) == nullptr && GetWindowTextLengthW(window) > 0 && (type == nullptr || wcscmp(name, type) == 0);
	}

	static bool IsEdge(HWND window)
	{
		return IsMain(window, L"Chrome_WidgetWin_1") && Path(window).ends_with(L"\\msedge.exe");
	}

	static bool IsFolder(HWND window)
	{
		wchar_t title[300] = {};
		GetWindowTextW(window, title, ARRAYSIZE(title));
		return IsMain(window, L"CabinetWClass") && wcsstr(title, FOLDER) != nullptr;
	}

	static bool IsCalculator(HWND window)
	{
		return IsMain(window, L"ApplicationFrameWindow") && Store::Id(window).starts_with(L"Microsoft.WindowsCalculator");
	}

	static bool IsPaint(HWND window)
	{
		return IsMain(window, nullptr) && Path(window).ends_with(L"\\mspaint.exe");
	}

	static void Try(const std::string& program, bool (*match)(HWND window), const std::vector<Step>& steps)
	{
		const std::vector<HWND> old = Window::List(match);
		auto list = [&old, match] { return Window::List([&old, match](HWND window) { return match(window) && std::find(old.begin(), old.end(), window) == old.end(); }); };
		const GUID viewed = Desks::Viewed();
		std::vector<HWND> seen;
		for (const Step& step : steps)
		{
			const size_t before = seen.size();
			const bool away = Window::IsAway(step.opener);
			Opener::Pass(step.opener);
			Child child(step.command, CREATE_NO_WINDOW);
			Clock::Wait(step.time, [&list, &seen] { for (HWND window : list()) if (Sample::IsSeen(window) && std::find(seen.begin(), seen.end(), window) == seen.end()) seen.push_back(window); });
			const std::vector<HWND> windows = list();
			const size_t here = std::count_if(windows.begin(), windows.end(), Sample::IsSeen);
			const std::string name = program + ", " + step.name;
			Report::Check(name, !windows.empty() && here == step.here);
			if (away) Report::Check(name + ": nothing appeared in front of you", seen.size() == before && windows.size() > here);
			Report::Check(name + ": you were not moved", Desks::Viewed() == viewed);
		}
		for (HWND window : list()) PostMessageW(window, WM_CLOSE, 0, 0);
		for (double end = Clock::Now() + 6000; !list().empty() && Clock::Now() < end;) Clock::Wait(100);
		Report::Check(program + ", its windows are closed again", list().empty());
	}
};

int wmain(int count, wchar_t** arguments)
{
	// Otherwise the terminal you start the tests in counts as the opener of everything.
	const std::wstring role = count > 1 ? arguments[1] : L"";
	if (role == L"run" || role == L"real") FreeConsole();
	wchar_t self[MAX_PATH] = {};
	GetModuleFileNameW(nullptr, self, ARRAYSIZE(self));
	CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
	if (std::optional<int> code = Tests::Play(role, self, count > 2 && wcscmp(arguments[2], L"away") == 0); code.has_value()) return *code;
	if (!Desks::Other().has_value())
	{
		std::cout << "FAIL  the tests need a second virtual desktop" << std::endl;
		return 1;
	}
	return role == L"real" ? Real::Run() : Tests::Run(self);
}
