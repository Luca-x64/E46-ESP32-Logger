"""PlatformIO hook: validate and compile the shared display configuration."""
Import('env')
import sys
from pathlib import Path
root = Path(env.subst('$PROJECT_DIR'))
sys.path.insert(0, str(root / 'scripts'))
from display_config import load_config, write_header

generated = Path(env.subst('$BUILD_DIR')) / 'generated'
generated.mkdir(parents=True, exist_ok=True)
write_header(load_config(root / 'config/display.json'), generated / 'display_config_generated.h')
env.Append(CPPPATH=[str(generated)])
