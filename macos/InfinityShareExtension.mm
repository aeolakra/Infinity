#import <Cocoa/Cocoa.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

@interface InfinityShareViewController : NSViewController
@end

@implementation InfinityShareViewController

- (void)loadView {
    self.view = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 1, 1)];
}

- (void)viewDidLoad {
    [super viewDidLoad];
    [self forwardSharedItemsAndFinish];
}

- (void)forwardSharedItemsAndFinish {
    NSExtensionContext* ctx = self.extensionContext;
    if (!ctx || ctx.inputItems.count == 0) {
        [ctx completeRequestReturningItems:@[] completionHandler:nil];
        return;
    }

    NSMutableArray<NSURL*>* collectedURLs = [NSMutableArray array];
    NSLock* lock = [[NSLock alloc] init];
    dispatch_group_t grp = dispatch_group_create();

    NSString* tmpDir = [NSTemporaryDirectory() stringByAppendingPathComponent:@"infinity_share_ext"];
    [[NSFileManager defaultManager] createDirectoryAtPath:tmpDir withIntermediateDirectories:YES attributes:nil error:nil];

    for (NSExtensionItem* item in ctx.inputItems) {
        for (NSItemProvider* prov in item.attachments) {
            if ([prov hasItemConformingToTypeIdentifier:UTTypeFileURL.identifier]) {
                dispatch_group_enter(grp);
                [prov loadItemForTypeIdentifier:UTTypeFileURL.identifier options:nil completionHandler:^(id<NSSecureCoding> data, NSError* err) {
                    (void)err;
                    NSURL* fileURL = nil;
                    NSObject* obj = (NSObject*)data;
                    if ([obj isKindOfClass:[NSURL class]]) {
                        fileURL = (NSURL*)obj;
                    } else if ([obj isKindOfClass:[NSData class]]) {
                        fileURL = [NSURL URLWithDataRepresentation:(NSData*)obj relativeToURL:nil];
                    }
                    if (fileURL && fileURL.isFileURL) {
                        [lock lock];
                        [collectedURLs addObject:fileURL];
                        [lock unlock];
                    }
                    dispatch_group_leave(grp);
                }];
            } else if ([prov hasItemConformingToTypeIdentifier:UTTypeItem.identifier]) {
                NSString* typeId = prov.registeredTypeIdentifiers.firstObject ?: UTTypeItem.identifier;
                dispatch_group_enter(grp);
                [prov loadFileRepresentationForTypeIdentifier:typeId completionHandler:^(NSURL* _Nullable url, NSError* _Nullable error) {
                    (void)error;
                    if (url && url.path) {
                        NSString* dst = [tmpDir stringByAppendingPathComponent:(url.lastPathComponent ?: @"shared.bin")];
                        [[NSFileManager defaultManager] removeItemAtPath:dst error:nil];
                        if ([[NSFileManager defaultManager] copyItemAtURL:url toURL:[NSURL fileURLWithPath:dst] error:nil]) {
                            [lock lock];
                            [collectedURLs addObject:[NSURL fileURLWithPath:dst]];
                            [lock unlock];
                        }
                    }
                    dispatch_group_leave(grp);
                }];
            }
        }
    }

    dispatch_group_notify(grp, dispatch_get_main_queue(), ^{
        if (collectedURLs.count > 0) {
            NSURL* appURL = [NSURL fileURLWithPath:@"/Applications/Infinity.app"];
            NSWorkspaceOpenConfiguration* cfg = [NSWorkspaceOpenConfiguration configuration];
            cfg.activates = YES;
            [[NSWorkspace sharedWorkspace] openURLs:collectedURLs
                               withApplicationAtURL:appURL
                                      configuration:cfg
                                  completionHandler:^(NSRunningApplication* app, NSError* error) {
                                      (void)app; (void)error;
                                      [ctx completeRequestReturningItems:@[] completionHandler:nil];
                                  }];
        } else {
            [ctx completeRequestReturningItems:@[] completionHandler:nil];
        }
    });
}

@end
