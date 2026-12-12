TARGET := iphone:clang:latest:15.0
ARCHS = arm64 arm64e

# rootless：Dopamine / roothide 引导下的插件包格式
THEOS_PACKAGE_SCHEME = rootless

include $(THEOS)/makefiles/common.mk

TWEAK_NAME = vcamrootless
vcamrootless_FILES = Tweak.xm VCConfig.m VCPlayer.m VCProxy.m VCPreview.m
vcamrootless_CFLAGS = -fobjc-arc -O2 -Wno-unused-function
vcamrootless_FRAMEWORKS = Foundation UIKit AVFoundation CoreMedia CoreVideo CoreImage QuartzCore ImageIO

include $(THEOS_MAKE_PATH)/tweak.mk

# 装完只重启 SpringBoard；目标 App 需要手动杀掉重开才会重新注入
after-install::
	install.exec "killall -9 SpringBoard" || true
