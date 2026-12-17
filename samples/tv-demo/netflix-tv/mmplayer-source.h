// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <dali-ui-foundation/public-api/views/video/video-source.h>
#include <dali/public-api/adaptor-framework/video-source-descriptor.h>

namespace NetflixTv
{
// The session belongs to the app in both modes. Only the rendering target changes.
inline Dali::Ui::VideoSource MakeMmPlayerSource(void* session, bool underlay)
{
  Dali::VideoSourceDescriptor source;
  source.SetProviderId("tizen.mmplayer");
  source.SetNativeSession(Dali::Any(session));
  source.SetOwnership(Dali::VideoSourceOwnership::EXTERNAL);
  source.SetRenderingMode(underlay ? Dali::VideoRenderingMode::UNDERLAY : Dali::VideoRenderingMode::NATIVE_IMAGE);
  return Dali::Ui::CreateVideoSource(source);
}
} // namespace NetflixTv
