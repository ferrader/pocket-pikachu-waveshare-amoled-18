# Script PlatformIO (extra_scripts, voir platformio.ini).
#
# La dépendance I2C_device_Arduino (tirée par RTC_NXP_Arduino) livre dans son dossier src/
# un exemple test_LM75B.cpp qui ne compile pas sur ESP32-S3 : son énumération utilise
# l'identifiant INTERRUPT, déjà défini comme macro par xtensa/config/specreg.h.
# Ce fichier n'est utilisé ni par RTC_NXP_Arduino ni par le projet : on l'exclut de la
# compilation sans modifier la bibliothèque installée dans .pio/libdeps.
Import("env")


def skip_node(env, node):
    return None


env.AddBuildMiddleware(skip_node, "*/I2C_device_Arduino/*test_LM75B.cpp")
