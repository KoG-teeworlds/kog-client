#import <Cocoa/Cocoa.h>

extern "C" int TWMain(int argc, const char **argv);

// True when the binary runs from an app bundle, whatever the bundle or its folder is called: the bundle used to be
// recognised by the name DDNet.app, so KoG-Client.app never found its data and showed a grey window. A binary started
// from the build directory has no Info.plist, so it keeps its working directory.
static BOOL IsRunningInsideAppBundle(void)
{
	NSBundle *pBundle = [NSBundle mainBundle];
	if(!pBundle)
		return NO;
	id pPackageType = [pBundle objectForInfoDictionaryKey:@"CFBundlePackageType"];
	return [pPackageType isKindOfClass:[NSString class]] && [pPackageType isEqualToString:@"APPL"];
}

int main(int argc, const char **argv)
{
	BOOL FinderLaunch = argc >= 2 && !strncmp(argv[1], "-psn", 4);

	if(IsRunningInsideAppBundle())
	{
		NSString *pResourcePath = [[NSBundle mainBundle] resourcePath];
		if(!pResourcePath)
			return -1;

		[[NSFileManager defaultManager] changeCurrentDirectoryPath:pResourcePath];
	}

	if(FinderLaunch)
	{
		const char *apArgv[2] = { argv[0], nullptr };
		return TWMain(1, apArgv);
	}
	else
		return TWMain(argc, argv);
}
