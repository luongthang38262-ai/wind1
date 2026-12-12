// VCPreview.h — 预览层覆盖（AVCaptureVideoPreviewLayer 不走 dataOutput，必须单独盖一层）
#import <Foundation/Foundation.h>
#import <AVFoundation/AVFoundation.h>

NS_ASSUME_NONNULL_BEGIN

/// 在 -layoutSublayers 里调，自愈式安装/更新/移除
void VCUpdatePreviewOverlay(AVCaptureVideoPreviewLayer *layer);

NS_ASSUME_NONNULL_END
