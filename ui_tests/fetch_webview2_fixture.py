"""CI-only pinned Microsoft WebView2 SDK, no NuGet install/build scripts."""
import argparse, hashlib, io, pathlib, urllib.request, zipfile
VERSION="1.0.3800.47"
PACKAGE_SHA512="10048ce88c166b7f29a563fcdb9487d71bac5723777cd0a98b5c5a0e71cff344551a0bc27410b0cb0f8482a9ecdec7454a45ad0d2a7ae998fc347ead15598889"
ASSETS={
 "WebView2.h":("build/native/include/WebView2.h","52174d99459f6c01927eb61671c22600e0aedbcdf59d38db36f52c32a6b55d61"),
 "WebView2EnvironmentOptions.h":("build/native/include/WebView2EnvironmentOptions.h","a83255409630e1bd99c6fa3b706c89bc4a2ce35a59e939f72119c57403e2bc2e"),
 "WebView2Loader.dll":("build/native/x64/WebView2Loader.dll","86545b66cdb0603bc26b626fb9ad610cb6e71f28d468f5ea66df23b03dda96d5"),
 "WebView2Loader.dll.lib":("build/native/x64/WebView2Loader.dll.lib","bfc8ccaaa056be95243a5b66a827e5849d2bb39676fca4dcc2053796d8e15c6d"),
 "LICENSE.txt":("LICENSE.txt","0af8f1b807512aae39c2ac1aa4d0cae65cabecb6fd554b8439a5162a0d6eca55"),
 "NOTICE.txt":("NOTICE.txt","106423785c5b7eba0a8e61d1837f2132e9c828e20ad530f565d981c1df60dd90"),
}
def extract(out):
    out.mkdir(parents=True,exist_ok=False)
    uri=f"https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/{VERSION}/microsoft.web.webview2.{VERSION}.nupkg"
    with urllib.request.urlopen(uri,timeout=60) as response:
        package=response.read(12_000_001)
    assert len(package)<=12_000_000 and hashlib.sha512(package).hexdigest()==PACKAGE_SHA512
    with zipfile.ZipFile(io.BytesIO(package)) as archive:
        for name,(path,digest) in ASSETS.items():
            info=archive.getinfo(path)
            assert not info.is_dir() and info.file_size<4_000_000
            value=archive.read(info)
            assert hashlib.sha256(value).hexdigest()==digest,name
            (out/name).write_bytes(value)
    print("Verified official WebView2 SDK 1.0.3800.47 headers, x64 loader and license/notice (CI only).")
if __name__=="__main__":
    parser=argparse.ArgumentParser()
    parser.add_argument("out",type=pathlib.Path)
    extract(parser.parse_args().out)
