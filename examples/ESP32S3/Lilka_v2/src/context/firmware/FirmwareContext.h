#pragma once

#include <esp_ota_ops.h>
#include <stdio.h>

#include <vector>

#include "context/IContext.h"
#include "manager/file/FileExplorer.h"
#include "widget/menu/FixedMenu.h"
#include "widget/progress/ProgressBar.h"

using namespace pixeler;

class FirmwareContext : public IContext
{
public:
  FirmwareContext();
  ~FirmwareContext() override;

protected:
  bool loop() override;
  void update() override;

private:
  enum Mode : uint8_t
  {
    MODE_FILES,
    MODE_INSTALL,
    MODE_WRITING,
  };

  void showFiles();
  void showInstallMenu();
  void showProgress();
  void startWriting(bool primary);
  void writeChunk();
  void finishWriting();
  void bootAlternative();
  bool loadAlternative();

  FileExplorer _explorer;
  String _selected_name;
  String _selected_path;
  String _alternative_name;
  FixedMenu* _menu{nullptr};
  ProgressBar* _progress{nullptr};
  FILE* _file{nullptr};
  const esp_partition_t* _target{nullptr};
  esp_ota_handle_t _ota_handle{0};
  uint8_t* _buffer{nullptr};
  uint32_t _file_size{0};
  uint32_t _written{0};
  Mode _mode{MODE_FILES};
  bool _ota_active{false};
  bool _primary{false};
};
