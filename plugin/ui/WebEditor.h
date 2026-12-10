// FCP HOMER - finestra del plugin: l'interfaccia HTML (ui/) in una WKWebView collegata al nucleo (HomerCore).
// Copyright (C) 2026 Feliciano Chiriaco - AGPL-3.0-only
#pragma once

namespace homer { class HomerCore; }

// Crea la vista (NSView*, +1: chi la riceve la rilascia con homerReleaseEditor o CFRelease).
void* homerCreateEditor(homer::HomerCore* core, const char* uiDir, double width, double height);
void homerReleaseEditor(void* view);
void homerAttachEditor(void* view, void* parent);
void homerResizeEditor(void* view, double width, double height);
// Cartella Resources/ui del bundle che contiene questo codice (vuota se non trovata).
const char* homerUiDir();

// Dimensioni predefinite della finestra (il rack si scala sempre intero, vedi fit() in ui/app.js)
constexpr double kHomerEditorWidth = 1116, kHomerEditorHeight = 660;
