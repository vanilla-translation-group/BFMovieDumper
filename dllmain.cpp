#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <string>
#include <filesystem>
#include <algorithm>
#include <functional>
#include <windows.h>
#include <psapi.h>
#include <atlbase.h>
#include <atltypes.h>
#include <atlstr.h>
#include <atlapp.h>
#include <atlwin.h>
#include <atlframe.h>
#include <atlctrls.h>
#include <atldlgs.h>
#include "bitmap.h"

#pragma comment(lib, "user32.lib")
#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

using namespace std;
using namespace std::filesystem;

CAppModule _Module;

typedef void (__stdcall *TargetFunc)(long *param_1, uint8_t *data, int frame);

typedef struct {
	char magic[16];
	int dword1;
	int width;
	int height;
	int bpp;
	int dword5;
	int dword6;
	int frame_count;
	int dword8;
	int dword9;
	int dword10;
	int dword11;
	int dword12;
} BMHeader;

TargetFunc find_target() {
	const uint8_t sig[] = "\x8B\x44\x24\x0C\x8B\x54\x24\x08\x6A\x00\x50\x8B\x44\x24\x0C\x52\x50";

	HANDLE hProcess = GetCurrentProcess();
	HMODULE hModule = GetModuleHandle(nullptr);
	MODULEINFO modInfo;
	GetModuleInformation(hProcess, hModule, &modInfo, sizeof(modInfo));
	uint8_t *addr = (uint8_t *)modInfo.lpBaseOfDll;
	while (addr < (uint8_t *)modInfo.lpBaseOfDll + modInfo.SizeOfImage) {
		MEMORY_BASIC_INFORMATION mbi;
		VirtualQuery(addr, &mbi, sizeof(mbi));
		addr = (uint8_t *)mbi.BaseAddress;
		if (mbi.Protect & PAGE_EXECUTE_READ) {
			auto pos = search(
				addr, addr + mbi.RegionSize,
				boyer_moore_horspool_searcher(sig, sig + sizeof(sig) - 1)
			);
			if (pos != addr + mbi.RegionSize) {
				return (TargetFunc) pos; // 0x463e00
			}
		}
		addr += mbi.RegionSize;
	}
	return nullptr;
}

__declspec(dllexport) bool extract(const char *inpath, const char *outpath, TargetFunc func) {
	FILE *fp = fopen(inpath, "rb");
	if (!fp) return false;
	fseek(fp, 0, SEEK_END);
	long size = ftell(fp);
	fseek(fp, 0, SEEK_SET);

	BMHeader *header = (BMHeader *)malloc(size);
	// fread(&header, sizeof(header), 1, fp);
	fread(header, 1, size, fp);
	if (strcmp(header->magic, "BF_Movie_______") != 0) {
		return false;
	}

	long param[] = {
		0, // buffer
		0, // unknown
		header->width,
		header->height,
		header->dword5
	};
	bool has_alpha = header->bpp == 32;
	long buffer_size = MakeRGBABMP(nullptr, header->width, header->height, nullptr, has_alpha);
	auto buffer = (uint8_t *)malloc(buffer_size);
	param[0] = (long)buffer + buffer_size - header->width * header->height * 4;

	for (int i = 0; i < header->frame_count; i++) {
		func(param, (uint8_t *)header, i);
		MakeRGBABMP((uint8_t *)param[0], header->width, header->height, buffer, has_alpha);
		auto outstr = path(outpath) / (to_string(i) + ".bmp");
		FILE *fo = fopen(outstr.string().c_str(), "wb");
		if (!fo) return false;
		fwrite(buffer, 1, buffer_size, fo);
		fclose(fo);
	}

	fclose(fp);
	free(buffer);
	free(header);
	return true;
}

#define IDC_INPUT_EDIT  1001
#define IDC_INPUT_BTN   1002
#define IDC_OUTPUT_EDIT 1003
#define IDC_OUTPUT_BTN  1004
#define IDC_EXTRACT_BTN 1005

class CMainWindow : public CWindowImpl<CMainWindow> {
	CEdit m_inputEdit;
	CEdit m_outputEdit;
	CFont m_font, m_font2;
	HBRUSH m_whiteBrush;
	TargetFunc m_func;

	BEGIN_MSG_MAP(CMainWindow)
		MESSAGE_HANDLER(WM_CREATE, OnCreate)
		MESSAGE_HANDLER(WM_CTLCOLORSTATIC, OnCtlColor)
		MESSAGE_HANDLER(WM_CTLCOLORBTN, OnCtlColor)
		COMMAND_ID_HANDLER(IDC_INPUT_BTN, OnSelectInput)
		COMMAND_ID_HANDLER(IDC_OUTPUT_BTN, OnSelectOutput)
		COMMAND_ID_HANDLER(IDC_EXTRACT_BTN, OnExtract)
	END_MSG_MAP()

	LRESULT OnCreate(UINT, WPARAM, LPARAM, BOOL&) {
		m_func = find_target();
		if (!m_func) {
			::MessageBox(nullptr, "Try an older game? > <", "initialization failed", MB_OK);
			ExitProcess(0);
		}

		m_whiteBrush = CreateSolidBrush(RGB(255, 255, 255));
		m_font.CreatePointFont(100, "Microsoft Yahei UI");
		m_font2.CreatePointFont(120, "Segoe UI");

		CreateWindow("STATIC", ".bm input file:",
			WS_CHILD | WS_VISIBLE,
			10, 10, 100, 30, m_hWnd, nullptr, NULL, NULL);

		m_inputEdit.Create(m_hWnd, CRect(120, 10, 345, 40),
			nullptr, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
			0, IDC_INPUT_EDIT);

		CreateWindow("BUTTON", "...",
			WS_CHILD | WS_VISIBLE,
			350, 10, 30, 30, m_hWnd, (HMENU)IDC_INPUT_BTN, nullptr, NULL);

		CreateWindow("STATIC", "output folder:",
			WS_CHILD | WS_VISIBLE,
			10, 70, 100, 30, m_hWnd, nullptr, NULL, NULL);

		m_outputEdit.Create(m_hWnd, CRect(120, 70, 345, 100),
			nullptr, WS_CHILD | WS_VISIBLE | WS_BORDER | ES_AUTOHSCROLL,
			0, IDC_OUTPUT_EDIT);

		CreateWindow("BUTTON", "...",
			WS_CHILD | WS_VISIBLE,
			350, 70, 30, 30, m_hWnd, (HMENU)IDC_OUTPUT_BTN, nullptr, NULL);

		CreateWindow("BUTTON", "Let's Fxxking GO",
			WS_CHILD | WS_VISIBLE | BS_DEFPUSHBUTTON,
			250, 120, 120, 40, m_hWnd, (HMENU)IDC_EXTRACT_BTN, nullptr, NULL);

		HWND child = ::GetWindow(m_hWnd, GW_CHILD);
		char className[50];

		while (child) {
			GetClassName(child, className, 50);
			if (stricmp(className, "STATIC") != 0)
				SendMessage(child, WM_SETFONT, (WPARAM)m_font.m_hFont, TRUE);
			else
				SendMessage(child, WM_SETFONT, (WPARAM)m_font2.m_hFont, TRUE);
			child = ::GetWindow(child, GW_HWNDNEXT);
		}

		return 0;
	}

	LRESULT OnCtlColor(UINT, WPARAM wParam, LPARAM, BOOL&) {
		HDC hdc = (HDC)wParam;

		SetBkColor(hdc, RGB(255, 255, 255));

		return (LRESULT)m_whiteBrush;
	}

	LRESULT OnSelectInput(WORD, WORD, HWND, BOOL&) {
		COMDLG_FILTERSPEC fileTypes[] = {
			{ L"BF Movie", L"*.bm" },
			{ L"All", L"*.*" }
		};
		CShellFileOpenDialog dlg(
			nullptr, FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST, nullptr, fileTypes, 2);

		if (dlg.DoModal() == IDOK) {
			CString inpath;
			dlg.GetFilePath(inpath);
			m_inputEdit.SetWindowText(inpath);
		}

		return 0;
	}

	LRESULT OnSelectOutput(WORD, WORD, HWND, BOOL&) {
		CShellFileOpenDialog dlg(
			nullptr, FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST | FOS_PICKFOLDERS);

		if (dlg.DoModal() == IDOK) {
			CString outpath;
			dlg.GetFilePath(outpath);
			m_outputEdit.SetWindowText(outpath);
		}

		return 0;
	}

	LRESULT OnExtract(WORD, WORD, HWND, BOOL&) {
		char inpath[MAX_PATH], outpath[MAX_PATH];
		m_inputEdit.GetWindowText(inpath, MAX_PATH);
		m_outputEdit.GetWindowText(outpath, MAX_PATH);

		if (!extract(inpath, outpath, m_func)) {
			::MessageBox(nullptr, "wtf", "extraction failed", MB_OK);
		}

		return 0;
	}
};

DWORD WINAPI _main(LPVOID lpParameter) {
	HINSTANCE hinstDLL = (HINSTANCE) lpParameter;
	_Module.Init(nullptr, hinstDLL);
	CMessageLoop theLoop;
	_Module.AddMessageLoop(&theLoop);

	CMainWindow wnd;
	wnd.Create(nullptr, CRect(0, 0, 400, 200), "BGI BF_Movie Dumper", WS_OVERLAPPEDWINDOW);
	wnd.ShowWindow(SW_SHOW);

	int nRet = theLoop.Run();

	_Module.RemoveMessageLoop();
	_Module.Term();
	return nRet;
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpvReserved) {
	switch (fdwReason) {
		case DLL_PROCESS_ATTACH:
			CreateThread(nullptr, 0, _main, hinstDLL, 0, nullptr);
			break;
	}
	return TRUE;
}
