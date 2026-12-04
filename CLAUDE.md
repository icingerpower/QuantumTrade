# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project overview

QuantumTrade is a Qt Widgets desktop app (C++20, Qt 6, CMake) for retrieving financial time-series data (stocks/crypto/currencies), computing technical indicators, and building predictive models on top of them. There is no README, test suite, or CI config in this repo — this file is the primary reference.

## Build

This repo cannot be built standalone: `CMakeLists.txt` includes `../common/workingdirectory/workingdirectory.cmake` and references `../common/types/types.{h,cpp}` with relative paths. It must be checked out as a sibling directory of `common` (i.e. both under the same parent, e.g. `~/Applications/QuantumTrade` and `~/Applications/common`), and `common` must be present on disk.

```bash
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Debug
cmake --build .
```

Qt 6 (falls back to Qt 5) with components `Widgets Charts Sql Network` is required (`find_package` in `CMakeLists.txt`). `CMAKE_AUTOUIC`/`AUTOMOC`/`AUTORCC` are all on, so `.ui` files and `Q_OBJECT` classes are processed automatically — no manual moc/uic steps needed. There is no CLI test runner or lint config in the repo; verification is manual (build + run the GUI).

## Architecture

### Module layout and CMake includes

Sources are aggregated via nested `*.cmake` files, each defining a `_FILES` list, all pulled together in `model/model.cmake` and consumed by the top-level `CMakeLists.txt`:
- `model/pairs/pairs.cmake` — tradable instruments and DB access (`PAIRS_FILES`)
- `model/readers/readers.cmake` — data source connectors (`READERS_FILES`)
- `model/functions/functions.cmake` — value transforms (`FUNCTION_FILES`)
- `model/indicators/indicators.cmake` — technical indicators (`INDICATOR_FILES`)
- `model/prediction/prediction.cmake` — covariance/regression pipeline (`PREDICTION_FILES`)

When adding a new class to one of these subsystems, add its `.h`/`.cpp` to the matching `*_FILES` list in the local `.cmake` file — CMake source lists here are maintained by hand, not globbed.

### Self-registering plugin pattern (functions, indicators, stream readers)

`FunctionAbstract`, `IndicatorAbstract`, and `StreamReaderAbstract` each keep a private static registry (`ALL_FUNCTIONS`, `ALL_INDICATORS`, `ALL_STREAM_READERS`) and expose a nested `Recorder` helper class. Concrete implementations register themselves at static-init time via a macro (`RECORD_FUNCTION`, `RECORD_INDICATOR`, `RECORD_STREAMER`) placed in the `.cpp` file, e.g.:

```cpp
RECORD_INDICATOR(IndicatorRSI)
```

This instantiates a static instance of the class and a `Recorder` that appends it to the registry — there is no central factory switch statement to update. To add a new indicator/function/reader, subclass the relevant abstract base, implement its pure virtuals, and add the `RECORD_*` macro call plus the new files in the subsystem's `.cmake` list.

### Data model: pairs, ticks, and per-tick SQLite storage

- `VariableAbstract` (`model/pairs/`) is the base for anything with a time series: `Pair` → `Stock` / `Crypto` / `Currency`.
- `Tick` (`model/pairs/Tick.h`) represents a sampling granularity (`TICK_MIN_1` … `TICK_DAY_1`), each with a fixed `TICKS`/`TICKS_BY_ID` static registry (not a plugin pattern — a fixed enum-like list).
- Storage: one SQLite file per variable named `<name()>.db` (via `QSqlDatabase::addDatabase("QSQLITE", ...)`, one connection per tick id), and inside it one table per tick granularity named `values_<tickId>` (`VariableAbstract::getTableName`). `VariableAbstract::setDatabaseFolder()` must be called once at startup (done in `main.cpp`) before any DB access.
- `StreamReaderAbstract` subclasses (e.g. `StreamReaderAalphavantageStock`) fetch missing data from external APIs and call `VariableAbstract::recordInDatabase(...)` to persist it; `Job` is a simple mutex-guarded running/stop flag threaded through long-running reads so the GUI can cancel them.

### Templates and the "Selected" proxy-model pattern

A "template" (`TemplateManager`, `model/TemplateManager.h`) is a named, persisted configuration bundle identified by a `templateId`; `TemplateParams` holds its scalar settings (tick size, lookback days, PCA components, stop-loss/take-profit, etc.), all backed by `QSettings` under per-template keys (`SETTINGS_KEY_BASE` + id).

`TradingPairs` and `IndicatorsSelected`'s sibling `Indicators` model expose the *full* universe of pairs/indicators as `QAbstractTableModel`s; `TradingPairsSelected` / `IndicatorsSelected` / `TemplateParamsSelected` are `QSortFilterProxyModel`s scoped to one `templateId` that filter down to what's checked/relevant for that template. GUI panes bind to the "Selected" proxy, not the base model, when the context is template-specific.

### Prediction pipeline

`model/prediction/`: `CovMatrix` computes a running mean/covariance/correlation matrix (Welford's online algorithm) over the selected pairs + indicator + function outputs, and can report the most-correlated variables per column. `RegressionAbstract` (currently just a stubbed-out comment block) and `PredictionRunner` are meant to build per-variable predictive models on top of `CovMatrix` output — this pipeline is under active development (note: `model/acp/` — an older PCA-based approach — was just deleted in favor of this `model/prediction/` module; `model/prediction/` is not yet committed).

### GUI structure

`MainWindow` hosts a tabbed set of `QWidget` panes, each with its own `.ui` file and thin controller class: `PaneTemplates` (create/select/filter templates), `PaneData` (select pairs/indicators for the active template, trigger data retrieval jobs, display charts via `QtCharts`), `PaneModels`, `PaneSimulation`, `PaneSettings`. Panes talk to the model layer through the singleton/instance-per-template accessors (`TemplateManager::instance()`, `TradingPairs::instance(templateId)`, etc.) rather than owning model state themselves.

### Shared `common` library

Cross-project infrastructure lives in the sibling `../common` repo and is pulled in by relative path, not as a git submodule: `common/workingdirectory` (working-directory/config selection dialog, dark palette), `common/types`, `common/utils` (`SortedMap` used throughout for ordered params, CSV/file utils). Treat `common` as an external dependency — check there before assuming a utility doesn't exist.
