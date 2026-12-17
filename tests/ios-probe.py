"""Build a simulator-only app for local validation in actual UIKit WebKit.

Never signs or deploys to a physical device. Use the resulting bundle with
a dedicated temporary CoreSimulator device, and serve the static project
on loopback port 8639. Run touch, pace, endurance, power, film and watch separately.
"""
from pathlib import Path
import sys
import plistlib
import shutil
import os
import subprocess

developer=Path(os.getenv('DEVELOPER_DIR','/Applications/Xcode.app/Contents/Developer'))
swift=developer/'Toolchains/XcodeDefault.xctoolchain/usr/bin/swiftc'
sdk=developer/'Platforms/iPhoneSimulator.platform/Developer/SDKs/iPhoneSimulator.sdk'
minimum='26.0'
root=Path(__file__).resolve().parent
out=Path(sys.argv[1])/'FlightProbe.app'
out.mkdir(parents=True,exist_ok=True)
plist=dict(CFBundleIdentifier='local.flight.saturn.simulatorprobe',CFBundleExecutable='FlightProbe',
           CFBundlePackageType='APPL',CFBundleDevelopmentRegion='en',CFBundleName='FlightProbe',
           CFBundleVersion='1',CFBundleShortVersionString='1.0',CFBundleInfoDictionaryVersion='6.0',
           CFBundleSupportedPlatforms=['iPhoneSimulator'],LSRequiresIPhoneOS=True,
           UIApplicationSceneManifest={'UIApplicationSupportsMultipleScenes':False,'UISceneConfigurations':{}},
           UILaunchScreen={},MinimumOSVersion=minimum,NSAppTransportSecurity={'NSAllowsLocalNetworking':True},
           UIDeviceFamily=[1,2],UISupportedInterfaceOrientations=['UIInterfaceOrientationPortrait',
               'UIInterfaceOrientationLandscapeLeft','UIInterfaceOrientationLandscapeRight'])
(out/'Info.plist').write_bytes(plistlib.dumps(plist))
for name in ('probe.js','continuous.js'):
    shutil.copyfile(root/name,out/name)
subprocess.run([swift,'-target',f'arm64-apple-ios{minimum}-simulator','-sdk',sdk,'-swift-version','6',
      '-module-cache-path',out.parent/'phone-modcache','-suppress-warnings',
      root/'webkit.swift','-o',out/'FlightProbe'],check=True)
print(out)

