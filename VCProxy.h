// VCProxy.h — 委托代理（摄像头帧、录像文件都走这里）
#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, VCProxySlot) {
    VCProxySlotVideoOutput = 0,
    VCProxySlotFileOutput  = 1,
};

/// 关联对象挂载：proxy 必须被 output 强持有，否则方法返回后立刻释放 → 悬指针
void VCProxyAttach(id object, VCProxySlot slot, id _Nullable proxy);
id _Nullable VCProxyPeek(id object, VCProxySlot slot);

/// 目标帧该套的 EXIF 旋转（1/3/6/8）：配置强制优先，否则跟随 connection.videoOrientation
NSUInteger VCOrientationForConnection(AVCaptureConnection * _Nullable connection);

#pragma mark - AVCaptureVideoDataOutput

@interface VCProxy : NSObject <AVCaptureVideoDataOutputSampleBufferDelegate>
@property (nonatomic, weak, readonly, nullable) id real;
- (instancetype)initWithReal:(id)real;
@end

#pragma mark - AVCaptureFileOutput（录像）

@interface VCFileProxy : NSObject <AVCaptureFileOutputRecordingDelegate>
@property (nonatomic, weak, readonly, nullable) id real;
- (instancetype)initWithReal:(id)real;
- (void)bindAppURL:(NSURL *)appURL temporaryURL:(NSURL *)tmpURL;
@end

NS_ASSUME_NONNULL_END
