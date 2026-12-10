// FCP HOMER - codici dell'Audio Unit (devono coincidere con Info.plist del bundle .component).
// Copyright (C) 2026 Feliciano Chiriaco - AGPL-3.0-only
#pragma once

#define kHomerAUType 'aufx'
#define kHomerAUSubtype 'Homr'
#define kHomerAUManufacturer 'Fcpl'
#define HOMER_AU_BUNDLE_ID "it.felicianochiriaco.homer.au"
#define HOMER_AU_VIEW_CLASS "FCPHomerAUViewFactory"
// Proprieta' privata: puntatore al nucleo, per la finestra (stesso processo)
#define kHomerAUPropertyCore 64000
