# Le esptool imposé dans platformio.ini (4.8.1) a besoin du module Python « intelhex », que la
# plateforme espressif32 6.9.0 n'installe pas. On l'installe une fois, avec le Python qui fait
# tourner PlatformIO, avant la compilation.
Import("env")

try:
    import intelhex  # noqa: F401
except ImportError:
    print("Installation du module Python intelhex, demandé par esptool...")
    env.Execute('"$PYTHONEXE" -m pip install -q "intelhex>=2.3.0"')
