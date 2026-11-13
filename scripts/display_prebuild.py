"""PlatformIO hook: validate and compile the shared display configuration."""
Import('env')
import sys
from pathlib import Path
root = Path(env.subst('$PROJECT_DIR'))
sys.path.insert(0, str(root / 'scripts'))
from display_config import load_config, write_header
write_header(load_config(root / 'config/display.json'), root / 'include/display_config_generated.h')
