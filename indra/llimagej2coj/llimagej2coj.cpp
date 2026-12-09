/**
 * @file llimagej2coj.cpp
 * @brief This is an implementation of JPEG2000 encode/decode using OpenJPEG.
 *
 * $LicenseInfo:firstyear=2006&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
 * Modifications Copyright (C) 2026 - Allyn Viewer
 * 
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 * 
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 * 
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 * 
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */
#include "linden_common.h"
#include "llimagej2coj.h"
#include "openjpeg.h"
LLImageJ2CImpl* fallbackCreateLLImageJ2CImpl()
{
	return new LLImageJ2COJ();
}
void fallbackDestroyLLImageJ2CImpl(LLImageJ2CImpl* impl)
{
	delete impl;
	impl = NULL;
}
const char* fallbackEngineInfoLLImageJ2CImpl()
{
	static std::string version_string = std::string("OpenJPEG: ")
		+ opj_version();
	return version_string.c_str();
}
static std::string chomp(const char* msg)
{
	std::string message = msg;
	if (!message.empty())
	{
		size_t last = message.size() - 1;
		if (message[last] == '\n')
		{
			message.resize( last );
		}
	}
	return message;
}
void error_callback(const char* msg, void*)
{
	LL_DEBUGS() << "LLImageJ2COJ: " << chomp(msg) << LL_ENDL;
}
void warning_callback(const char* msg, void*)
{
	LL_DEBUGS() << "LLImageJ2COJ: " << chomp(msg) << LL_ENDL;
}
void info_callback(const char* msg, void*)
{
	LL_DEBUGS() << "LLImageJ2COJ: " << chomp(msg) << LL_ENDL;
}
LLImageJ2COJ::LLImageJ2COJ()
	: LLImageJ2CImpl()
{
}
LLImageJ2COJ::~LLImageJ2COJ()
{
}
BOOL LLImageJ2COJ::decodeImpl(LLImageJ2C &base, LLImageRaw &raw_image, F32 decode_time, S32 first_channel, S32 max_channel_count)
{
	U8* c_data = base.getData();
	S32 c_size = base.getDataSize();
	S32 position = 0;
	while (position < 1024 && position < (c_size - 7))
	{
		if (c_data[position] == 0xff && c_data[position + 1] == 0x64)
		{
			U8 high_byte = c_data[position + 2];
			U8 low_byte = c_data[position + 3];
			S32 c_length = (high_byte * 256) + low_byte;
			if (c_length > 200 || c_length < 4)
			{
				break;
			}
			if (position + 2 + c_length > c_size)
			{
				break;
			}
			if (position + 2 + c_length < c_size && c_data[position + 2 + c_length] != 0xff)
			{
				break;
			}
			raw_image.mComment.assign((char*)(c_data + position + 6), c_length - 4);
			break;
		}
		++position;
	}
	S32 data_size = base.getDataSize();
	S32 max_bytes = base.getMaxBytes() ? base.getMaxBytes() : data_size;
	S32 reduce = base.getDiscardLevel();
	if (reduce < 0)
	{
		reduce = 0;
	}
	opj_dparameters_t parameters;
	opj_event_mgr_t event_mgr = { };
	opj_image_t *image = nullptr;
	opj_dinfo_t* dinfo = nullptr;
	opj_cio_t *cio = nullptr;
	event_mgr.error_handler = error_callback;
	event_mgr.warning_handler = warning_callback;
	event_mgr.info_handler = info_callback;
	opj_set_default_decoder_parameters(&parameters);
	parameters.cp_reduce = reduce;
	dinfo = opj_create_decompress(CODEC_J2K);
	opj_set_event_mgr((opj_common_ptr)dinfo, &event_mgr, stderr);
	opj_setup_decoder(dinfo, &parameters);
	cio = opj_cio_open((opj_common_ptr)dinfo, c_data, max_bytes);
	image = opj_decode(dinfo, cio);
	opj_cio_close(cio);
	if (dinfo)
	{
		opj_destroy_decompress(dinfo);
	}
	U32 image_channels = 0;
	if (image)
	{
		image_channels = (U32)image->numcomps;
	}
	S32 channels = (S32)image_channels - first_channel;
	if (channels > max_channel_count)
	{
		channels = max_channel_count;
	}
	if (!image || !image->numcomps)
	{
		if (channels > 0 && raw_image.getComponents() != channels)
		{
			raw_image.resize(raw_image.getWidth(), raw_image.getHeight(), (S8)channels);
		}
		LL_DEBUGS("Texture") << "ERROR -> decodeImpl: failed to decode image!" << LL_ENDL;
		if (image)
		{
			opj_image_destroy(image);
		}
		base.decodeFailed();
		return TRUE;
	}
	S32 comp_width = image->comps[0].w;
	S32 f = image->comps[0].factor;
	S32 width = image->comps[0].w;
	S32 height = image->comps[0].h;
	if (channels < 1)
	{
		opj_image_destroy(image);
		base.decodeFailed();
		return TRUE;
	}
	raw_image.resize((U16)width, (U16)height, (S8)channels);
	U8 *rawp = raw_image.getData();
	if (!rawp)
	{
		opj_image_destroy(image);
		base.setLastError("Memory error");
		base.decodeFailed();
		return TRUE;
	}
	for (S32 comp = first_channel, dest = 0; comp < first_channel + channels; comp++, dest++)
	{
		if (image->comps[comp].data)
		{
			S32 offset = dest;
			for (S32 y = (height - 1); y >= 0; y--)
			{
				for (S32 x = 0; x < width; x++)
				{
					rawp[offset] = image->comps[comp].data[y * comp_width + x];
					offset += channels;
				}
			}
		}
		else
		{
			LL_DEBUGS("Texture") << "ERROR -> decodeImpl: failed! (OpenJPEG bug)" << LL_ENDL;
			base.decodeFailed();
		}
	}
	base.setDiscardLevel((S8)f);
	opj_image_destroy(image);
	return TRUE;
}
BOOL LLImageJ2COJ::encodeImpl(LLImageJ2C &base, const LLImageRaw &raw_image, const char* comment_text, F32 encode_time, BOOL reversible)
{
	const S32 MAX_COMPS = 5;
	opj_cparameters_t parameters;
	opj_event_mgr_t event_mgr = { };
	event_mgr.error_handler = error_callback;
	event_mgr.warning_handler = warning_callback;
	event_mgr.info_handler = info_callback;
	opj_set_default_encoder_parameters(&parameters);
	parameters.cod_format = 0;
	parameters.cp_disto_alloc = 1;
	if (reversible)
	{
		parameters.tcp_numlayers = 1;
		parameters.tcp_rates[0] = 0.0f;
	}
	else
	{
		parameters.tcp_numlayers = 5;
                parameters.tcp_rates[0] = 1920.0f;
                parameters.tcp_rates[1] = 480.0f;
                parameters.tcp_rates[2] = 120.0f;
                parameters.tcp_rates[3] = 30.0f;
		parameters.tcp_rates[4] = 10.0f;
		parameters.irreversible = 1;
		if (raw_image.getComponents() >= 3)
		{
			parameters.tcp_mct = 1;
		}
	}
	if (!comment_text)
	{
		parameters.cp_comment = (char *) "";
	}
	else
	{
		parameters.cp_comment = (char *) comment_text;
	}
	OPJ_COLOR_SPACE color_space = CLRSPC_SRGB;
	opj_image_cmptparm_t cmptparm[MAX_COMPS];
	opj_image_t * image = nullptr;
	S32 numcomps = llmin((S32)raw_image.getComponents(), MAX_COMPS);
	S32 width = raw_image.getWidth();
	S32 height = raw_image.getHeight();
	memset(&cmptparm[0], 0, MAX_COMPS * sizeof(opj_image_cmptparm_t));
	for(S32 c = 0; c < numcomps; c++) {
		cmptparm[c].prec = 8;
		cmptparm[c].bpp = 8;
		cmptparm[c].sgnd = 0;
		cmptparm[c].dx = parameters.subsampling_dx;
		cmptparm[c].dy = parameters.subsampling_dy;
		cmptparm[c].w = width;
		cmptparm[c].h = height;
	}
	image = opj_image_create(numcomps, &cmptparm[0], color_space);
	image->x1 = width;
	image->y1 = height;
	S32 i = 0;
	const U8 *src_datap = raw_image.getData();
	for (S32 y = height - 1; y >= 0; y--)
	{
		for (S32 x = 0; x < width; x++)
		{
			const U8 *pixel = src_datap + (y*width + x) * numcomps;
			for (S32 c = 0; c < numcomps; c++)
			{
				image->comps[c].data[i] = *pixel;
				pixel++;
			}
			i++;
		}
	}
	int codestream_length;
	opj_cio_t *cio = nullptr;
	opj_cinfo_t* cinfo = opj_create_compress(CODEC_J2K);
	opj_set_event_mgr((opj_common_ptr)cinfo, &event_mgr, stderr);
	opj_setup_encoder(cinfo, &parameters, image);
	cio = opj_cio_open((opj_common_ptr)cinfo, nullptr, 0);
	bool bSuccess = opj_encode(cinfo, cio, image, nullptr);
	if (!bSuccess)
	{
		opj_cio_close(cio);
		LL_DEBUGS("Texture") << "Failed to encode image." << LL_ENDL;
		return FALSE;
	}
	codestream_length = cio_tell(cio);
	base.copyData(cio->buffer, codestream_length);
	base.updateData();
	opj_cio_close(cio);
	opj_destroy_compress(cinfo);
	if(parameters.cp_matrice) free(parameters.cp_matrice);
	opj_image_destroy(image);
	return TRUE;
}
inline S32 extractLong4( U8 const *aBuffer, int nOffset )
{
	S32 ret = aBuffer[ nOffset ] << 24;
	ret += aBuffer[ nOffset + 1 ] << 16;
	ret += aBuffer[ nOffset + 2 ] << 8;
	ret += aBuffer[ nOffset + 3 ];
	return ret;
}
inline S32 extractShort2( U8 const *aBuffer, int nOffset )
{
	S32 ret = aBuffer[ nOffset ] << 8;
	ret += aBuffer[ nOffset + 1 ];
	return ret;
}
inline bool isSOC( U8 const *aBuffer )
{
	return aBuffer[ 0 ] == 0xFF && aBuffer[ 1 ] == 0x4F;
}
inline bool isSIZ( U8 const *aBuffer )
{
	return aBuffer[ 0 ] == 0xFF && aBuffer[ 1 ] == 0x51;
}
bool getMetadataFast( LLImageJ2C &aImage, S32 &aW, S32 &aH, S32 &aComps )
{
	const int J2K_HDR_LEN( 42 );
	const int J2K_HDR_X1( 8 );
	const int J2K_HDR_Y1( 12 );
	const int J2K_HDR_X0( 16 );
	const int J2K_HDR_Y0( 20 );
	const int J2K_HDR_NUMCOMPS( 40 );
	if( aImage.getDataSize() < J2K_HDR_LEN )
		return false;
	U8 const* pBuffer = aImage.getData();
	if( !isSOC( pBuffer ) || !isSIZ( pBuffer+2 ) )
		return false;
	S32 x1 = extractLong4( pBuffer, J2K_HDR_X1 );
	S32 y1 = extractLong4( pBuffer, J2K_HDR_Y1 );
	S32 x0 = extractLong4( pBuffer, J2K_HDR_X0 );
	S32 y0 = extractLong4( pBuffer, J2K_HDR_Y0 );
	S32 numComps = extractShort2( pBuffer, J2K_HDR_NUMCOMPS );
	aComps = numComps;
	aW = x1 - x0;
	aH = y1 - y0;
	return true;
}
BOOL LLImageJ2COJ::getMetadata(LLImageJ2C &base)
{
	base.updateRawDiscardLevel();
	S32 width(0);
	S32 height(0);
	S32 img_components(0);
	if ( getMetadataFast( base, width, height, img_components ) )
	{
		base.setSize(width, height, img_components);
		return TRUE;
	}
	opj_dparameters_t parameters;
	opj_event_mgr_t event_mgr = { };
	opj_image_t *image = nullptr;
	opj_dinfo_t* dinfo = nullptr;
	opj_cio_t *cio = nullptr;
	event_mgr.error_handler = error_callback;
	event_mgr.warning_handler = warning_callback;
	event_mgr.info_handler = info_callback;
	opj_set_default_decoder_parameters(&parameters);
	parameters.cp_limit_decoding=LIMIT_TO_MAIN_HEADER;
	dinfo = opj_create_decompress(CODEC_J2K);
	opj_set_event_mgr((opj_common_ptr)dinfo, &event_mgr, stderr);
	opj_setup_decoder(dinfo, &parameters);
	cio = opj_cio_open((opj_common_ptr)dinfo, base.getData(), base.getDataSize());
	image = opj_decode(dinfo, cio);
	opj_cio_close(cio);
	if(dinfo)
	{
		opj_destroy_decompress(dinfo);
	}
	if(!image)
	{
		LL_WARNS() << "ERROR -> getMetadata: failed to decode image!" << LL_ENDL;
		return FALSE;
	}
	img_components = image->numcomps;
	width = image->x1 - image->x0;
	height = image->y1 - image->y0;
	base.setSize(width, height, img_components);
	opj_image_destroy(image);
	return TRUE;
}
