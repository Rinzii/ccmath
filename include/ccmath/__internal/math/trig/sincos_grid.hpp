/*
 * Copyright (c) Ian Pike
 * Copyright (c) CCMath contributors
 *
 * CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
 * See LICENSE for more information.
 *
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 */

#pragma once

#include "../../config/abi.hpp"

/// \cond CCMATH_INTERNAL
CCM_BEGIN_INTERNAL_NAMESPACE

	namespace sincos_double_data
	{
		// Split sin and cos on the 1/32 grid, snapping nearby centers to multiples of pi/2.
		// python3 tools/generate.py sincos
		struct GridSample
		{
			double center;
			double sin_hi;
			double cos_hi;
			double sin_lo;
			double cos_lo;
		};

		// clang-format off
		inline constexpr double SMALL[2][6] = {
			{-0x1.5555555555555p-3, 0x1.1111111111002p-7, -0x1.a01a019fcbbf9p-13, 0x1.71de39a6fc0b1p-19, -0x1.ae62c1e3b7cep-26, 0x1.5f4ec7bd6d373p-33},
			{-0x1p-1, 0x1.55555555554eap-5, -0x1.6c16c16bf5439p-10, 0x1.a01a01266d1p-16, -0x1.27e42da73308ap-22, 0x1.1da43bc6e77b4p-29},
		};
		inline constexpr GridSample CENTERS[257] = {
			{0x0p+0, 0x0p+0, 0x1p+0, 0x0p+0, 0x0p+0},
			{0x0p+0, 0x0p+0, 0x1p+0, 0x0p+0, 0x0p+0},
			{0x1p-4, 0x1.ffaaaeeed4edbp-5, 0x1.ff0015549f4d3p-1, -0x1.2d16d32684b69p-59, 0x1.328387b99426fp-55},
			{0x1.8p-4, 0x1.7f701032550e4p-4, 0x1.fdc06bf7e6b9bp-1, 0x1.afc2d1800501ap-60, 0x1.31902b535f8dbp-55},
			{0x1p-3, 0x1.feaaeee86ee36p-4, 0x1.fc015527d5bd3p-1, -0x1.afcb2bcc6f03bp-59, 0x1.b68f35094efb8p-55},
			{0x1.4p-3, 0x1.3eb312c5d66cbp-3, 0x1.f9c340a7cc428p-1, 0x1.47d666b66cb91p-57, 0x1.c5b6b063b7462p-55},
			{0x1.8p-3, 0x1.7dc102fbaf2b5p-3, 0x1.f706bdf9ece1cp-1, 0x1.5ab50e23c97c3p-59, -0x1.698c80c36dcb4p-55},
			{0x1.cp-3, 0x1.bc6f84edc6199p-3, 0x1.f3cc7c3b3d16ep-1, 0x1.9c1a56a7b0cabp-57, -0x1.21a3ad28a3494p-57},
			{0x1p-2, 0x1.faaeed4f31577p-3, 0x1.f01549f7deea1p-1, -0x1.15d88508e32b8p-57, 0x1.d3c1e99e5cafdp-55},
			{0x1.2p-2, 0x1.1c37d64c6b876p-2, 0x1.ebe214f76efa8p-1, 0x1.46076fe0dcff4p-56, -0x1.02f9f12ba543ep-55},
			{0x1.4p-2, 0x1.3ad129769d3d8p-2, 0x1.e733ea0193d4p-1, 0x1.03d550487839ap-63, -0x1.6428b3546ce13p-55},
			{0x1.6p-2, 0x1.591bc9fa2f597p-2, 0x1.e20bf49acd6c1p-1, 0x1.7c74bac3fe0cbp-57, -0x1.660aec7ef636bp-58},
			{0x1.8p-2, 0x1.7710255764214p-2, 0x1.dc6b7eb995912p-1, -0x1.6ead7314bb6cep-57, 0x1.4b364776dcd35p-58},
			{0x1.ap-2, 0x1.94a6be9f546c5p-2, 0x1.d653f073e404p-1, -0x1.69ce13e683f58p-56, -0x1.76236434bec37p-55},
			{0x1.cp-2, 0x1.b1d8305321617p-2, 0x1.cfc6cfa52ad9fp-1, -0x1.ae242cb99f519p-56, 0x1.8b5b5508f2a0dp-55},
			{0x1.ep-2, 0x1.ce9d2e3d4a51fp-2, 0x1.c8c5bf8ce1a84p-1, -0x1.2fc8a12dae298p-57, 0x1.ab3d1a1590123p-56},
			{0x1p-1, 0x1.eaee8744b05fp-2, 0x1.c1528065b7d5p-1, -0x1.789b43c9b027dp-58, -0x1.892111312e828p-55},
			{0x1.1p-1, 0x1.0362939c69955p-1, 0x1.b96eeef58840ep-1, -0x1.2d8cd78397b01p-55, 0x1.45a3cc78fadep-58},
			{0x1.2p-1, 0x1.110d0c4b69c3bp-1, 0x1.b11d04162a4c6p-1, 0x1.d918998809981p-55, 0x1.1dd561efbc0c2p-56},
			{0x1.3p-1, 0x1.1e7343236574cp-1, 0x1.a85ed4373e02dp-1, 0x1.22a3fa4f41d5ap-56, 0x1.9be06385ec792p-57},
			{0x1.4p-1, 0x1.2b91dea88421ep-1, 0x1.9f368ed912f85p-1, -0x1.fa371db216abp-55, -0x1.1d200c5791606p-55},
			{0x1.5p-1, 0x1.386597456282bp-1, 0x1.95a67e00cb1fdp-1, -0x1.10fada93b07a8p-56, -0x1.0befda21f862dp-55},
			{0x1.6p-1, 0x1.44eb381cf386bp-1, 0x1.8bb105a5dc9p-1, -0x1.3ed6c1e6a5505p-55, 0x1.863e03e9474c1p-55},
			{0x1.7p-1, 0x1.511f9fd7b351cp-1, 0x1.8158a31916d5dp-1, -0x1.5c0e861c48831p-55, -0x1.de8b90b8228dep-57},
			{0x1.8p-1, 0x1.5cffc16bf8f0dp-1, 0x1.769fec655211fp-1, 0x1.96cb370eb578ap-55, -0x1.827d5cf8c68c5p-57},
			{0x1.9p-1, 0x1.6888a4e134b2fp-1, 0x1.6b898fa9efb5dp-1, -0x1.6b7d37644d5e6p-55, 0x1.15ac786ccf4b2p-56},
			{0x1.ap-1, 0x1.73b7680dea578p-1, 0x1.6018526f563dfp-1, -0x1.2248306dc12a2p-56, 0x1.46ca5e0e432dp-55},
			{0x1.bp-1, 0x1.7e893f5037959p-1, 0x1.544f10f592ca5p-1, 0x1.0eefbaa650c4cp-55, -0x1.e7ae8e6c7a62fp-55},
			{0x1.cp-1, 0x1.88fb7640b8da2p-1, 0x1.4830bd7d4ceb3p-1, -0x1.49987c11efaa3p-55, 0x1.df77ff20d5448p-55},
			{0x1.dp-1, 0x1.930b705f9f85ap-1, 0x1.3bc05f8b3a656p-1, -0x1.09ae60f413f4p-61, 0x1.dab7124aa8c6dp-55},
			{0x1.ep-1, 0x1.9cb6a9bbce64bp-1, 0x1.2f011326420e4p-1, -0x1.4f3e7a32f8d0cp-56, 0x1.8e30efe9e96c2p-56},
			{0x1.fp-1, 0x1.a5fab793d29c8p-1, 0x1.21f608107e37ap-1, 0x1.7482b1e8e6d85p-55, -0x1.0a3f22ad6358p-55},
			{0x1p+0, 0x1.aed548f090ceep-1, 0x1.14a280fb5068cp-1, 0x1.06374f484e288p-59, -0x1.b71edcc9344bcp-55},
			{0x1.08p+0, 0x1.b74427397fca2p-1, 0x1.0709d2b6b95eep-1, 0x1.da351af253ee4p-55, -0x1.71cc4ee678c32p-55},
			{0x1.1p+0, 0x1.bf4536c24bb85p-1, 0x1.f25ec6b852fc2p-2, 0x1.97632053703fp-55, 0x1.445cbca9a80a8p-56},
			{0x1.18p+0, 0x1.c6d67751be646p-1, 0x1.d62d52e9fdfa9p-2, 0x1.d163b7b4fe389p-56, 0x1.f6eae4ae67d35p-58},
			{0x1.2p+0, 0x1.cdf604a1cadcep-1, 0x1.b9865639d0596p-2, -0x1.6b50757f2fa4p-56, -0x1.931bd06786cb9p-56},
			{0x1.28p+0, 0x1.d4a216d89c717p-1, 0x1.9c70fa40c279dp-2, 0x1.d4810b29c8736p-55, -0x1.6346cef9b5fa7p-58},
			{0x1.3p+0, 0x1.dad902fa8ac87p-1, 0x1.7ef4842f0bccdp-2, 0x1.ea5e370875907p-58, 0x1.83529407722f1p-56},
			{0x1.38p+0, 0x1.e0993b54d68f6p-1, 0x1.611852fae0769p-2, -0x1.f26cc0d6a7cecp-58, -0x1.71272938d7ae8p-57},
			{0x1.4p+0, 0x1.e5e14fe11418cp-1, 0x1.42e3dd88bd952p-2, 0x1.f26492c1c25ap-57, -0x1.353a9f74bf255p-57},
			{0x1.48p+0, 0x1.eaafeea12b0c4p-1, 0x1.245eb0cdba154p-2, 0x1.d7af5fa4a5c74p-57, -0x1.c4555428fdfb4p-57},
			{0x1.5p+0, 0x1.ef03e3f3d42a2p-1, 0x1.05906dec537dap-2, 0x1.0572b0573c404p-59, 0x1.12c3f77448473p-61},
			{0x1.58p+0, 0x1.f2dc1ae18002ep-1, 0x1.cd0190985ef77p-3, -0x1.be7521dc7c74p-58, -0x1.11be2ffbeed45p-58},
			{0x1.6p+0, 0x1.f6379d619369dp-1, 0x1.8e6f075a987d6p-3, 0x1.6b296ac1928abp-55, 0x1.a57e7fd1918d8p-62},
			{0x1.68p+0, 0x1.f9159497e853fp-1, 0x1.4f78e46e35a46p-3, 0x1.66c77a4219a37p-56, -0x1.82bbe6c49f2bp-59},
			{0x1.7p+0, 0x1.fb75490a83c2cp-1, 0x1.102ee507ff5fp-3, 0x1.d9fbeed39ae46p-55, -0x1.77ec7eee89a9bp-57},
			{0x1.78p+0, 0x1.fd5622cf734eap-1, 0x1.a141b6a6da89dp-4, 0x1.576f5c33de713p-55, 0x1.dd0de04944ab6p-58},
			{0x1.8p+0, 0x1.feb7a9b2c6d8bp-1, 0x1.21bd54fc5f9a7p-4, -0x1.0c8f40129a886p-56, 0x1.0fcb936b1ce7ep-58},
			{0x1.88p+0, 0x1.ff9985549ce69p-1, 0x1.43e10afde8436p-5, 0x1.57aa6cfbfc93dp-55, -0x1.fc499d21a932p-60},
			{0x1.921fb54442d18p+0, 0x1p+0, 0x0p+0, -0x1.377ce858a5d48p-109, 0x1.1a62633145c07p-54},
			{0x1.921fb54442d18p+0, 0x1p+0, 0x0p+0, -0x1.377ce858a5d48p-109, 0x1.1a62633145c07p-54},
			{0x1.ap+0, 0x1.ff3f7ff74c9a7p-1, -0x1.bbd1afe4369efp-5, -0x1.10dae3aca52fep-55, 0x1.50fbc01ce6562p-59},
			{0x1.a8p+0, 0x1.fe21b9c319278p-1, -0x1.5d97a825ea2aap-4, 0x1.8ac14da77e504p-59, -0x1.72c8c2a1b0d92p-58},
			{0x1.bp+0, 0x1.fc846dc89c3afp-1, -0x1.dcef1441cb33cp-4, 0x1.75931f07e378ap-55, -0x1.f2bc7445c5208p-58},
			{0x1.b8p+0, 0x1.fa680358ad68ap-1, -0x1.2de7a38a3ff6fp-3, 0x1.89f16c1748c9ap-55, 0x1.054bfdacd158ep-59},
			{0x1.cp+0, 0x1.f7cd018b18246p-1, -0x1.6d0c449d3e98ap-3, -0x1.c06b85582fc39p-56, -0x1.623c28c417034p-58},
			{0x1.c8p+0, 0x1.f4b40f1cd6831p-1, -0x1.abd5a485cce28p-3, 0x1.98c5d3c1c9353p-55, -0x1.ebfb11995e71ep-62},
			{0x1.dp+0, 0x1.f11df24662dadp-1, -0x1.ea34113fa728fp-3, -0x1.09b7c1ab8f94bp-56, 0x1.abd498353e0e9p-57},
			{0x1.d8p+0, 0x1.ed0b908a2aac3p-1, -0x1.140bf9c1636a7p-2, -0x1.4ece5211b2c6ap-56, 0x1.4fbce747bfd47p-58},
			{0x1.ep+0, 0x1.e87dee7b2f393p-1, -0x1.32b8e9548fce1p-2, -0x1.06241f0ee831p-59, 0x1.3fc0930cc38b6p-56},
			{0x1.e8p+0, 0x1.e3762f7be2204p-1, -0x1.51192c465a31bp-2, -0x1.0272412ab7375p-55, -0x1.053ee416dfe5ap-56},
			{0x1.fp+0, 0x1.ddf595754e444p-1, -0x1.6f252aae8625bp-2, -0x1.4ce8990cb150ep-56, 0x1.ae75f52c15a19p-57},
			{0x1.f8p+0, 0x1.d7fd80869f372p-1, -0x1.8cd561b589476p-2, -0x1.c342d6d256f85p-57, -0x1.acf78510604dap-59},
			{0x1p+1, 0x1.d18f6ead1b446p-1, -0x1.aa22657537205p-2, -0x1.02a3dbf3bffb2p-56, 0x1.6f3341d4d1235p-56},
			{0x1.04p+1, 0x1.caacfb64a61cdp-1, -0x1.c704e2d3b0cbfp-2, -0x1.fbf52442206c4p-56, 0x1.0908c2140ecf5p-60},
			{0x1.08p+1, 0x1.c357df40e4024p-1, -0x1.e375a15821ab9p-2, -0x1.f162bd32468fep-56, -0x1.a0e030d758208p-59},
			{0x1.0cp+1, 0x1.bb91ef7f1729ep-1, -0x1.ff6d84f8d3facp-2, 0x1.ba36b4a8034e5p-59, -0x1.b3aa6bb754ef4p-59},
			{0x1.1p+1, 0x1.b35d1d90d2dd6p-1, -0x1.0d72c7f114e12p-1, -0x1.d3d716afba31dp-57, 0x1.6788abb417645p-55},
			{0x1.14p+1, 0x1.aabb769fa1ad3p-1, -0x1.1aeb721b04367p-1, 0x1.ead5c74acefc3p-55, -0x1.4ee940f7119e4p-56},
			{0x1.18p+1, 0x1.a1af2309bdca6p-1, -0x1.281d62e1a3938p-1, -0x1.8b169e843eaf8p-55, 0x1.6a2cae7608016p-55},
			{0x1.1cp+1, 0x1.983a65d7fc58p-1, -0x1.35054dda59168p-1, 0x1.d8dba65860c9p-55, -0x1.664c0a672acb8p-55},
			{0x1.2p+1, 0x1.8e5f9c2d0e3a9p-1, -0x1.419ff91b9ba6dp-1, 0x1.5dc0da4ffdf4ep-55, 0x1.9a10a4b5cbe7ep-55},
			{0x1.24p+1, 0x1.84213cae3a92p-1, -0x1.4dea3e0b69097p-1, 0x1.298047b6629bap-55, -0x1.2bc301ec35804p-55},
			{0x1.28p+1, 0x1.7981d6e5b8b11p-1, -0x1.59e10a28e82edp-1, -0x1.9fcdb3acf5b7p-57, 0x1.f53d598593a6cp-57},
			{0x1.2cp+1, 0x1.6e84129ed0f95p-1, -0x1.65815fd1054fdp-1, 0x1.a56bab25774afp-55, -0x1.a156030f696b6p-55},
			{0x1.3p+1, 0x1.632aaf3bed93bp-1, -0x1.70c856fdd6b67p-1, 0x1.0637f900540a7p-60, 0x1.a18459c4d6abdp-55},
			{0x1.34p+1, 0x1.57788306c57f6p-1, -0x1.7bb31e009a57bp-1, 0x1.a7131e3be9006p-56, 0x1.541fc31d208bdp-55},
			{0x1.38p+1, 0x1.4b707a7acdecdp-1, -0x1.863efa361dc25p-1, -0x1.ef71ae7061d34p-55, -0x1.5e50f57769cbap-56},
			{0x1.3cp+1, 0x1.3f15978a1f45fp-1, -0x1.906948b56347dp-1, -0x1.be1f86c7149adp-56, 0x1.26b777679a478p-57},
			{0x1.4p+1, 0x1.326af0dcfcab1p-1, -0x1.9a2f7ef858b7dp-1, -0x1.fd42734161659p-55, -0x1.587cfaa17e973p-56},
			{0x1.44p+1, 0x1.2573b10c2dffep-1, -0x1.a38f2b7e75819p-1, 0x1.0cb85186507c5p-56, 0x1.bd5e7c6d218f8p-57},
			{0x1.48p+1, 0x1.183315d65df2ap-1, -0x1.ac85f6691793ep-1, -0x1.41089cbc8c0afp-55, 0x1.eb962bc7b74ap-55},
			{0x1.4cp+1, 0x1.0aac6f50aea35p-1, -0x1.b511a21177e5ep-1, -0x1.49fd3bc15c939p-55, -0x1.75f0809e1e829p-55},
			{0x1.5p+1, 0x1.f9c63e25718c7p-2, -0x1.bd300b98112c3p-1, -0x1.da7d3b28b8de6p-58, -0x1.0e2cbb26ca4edp-55},
			{0x1.54p+1, 0x1.ddb52ebc547f7p-2, -0x1.c4df2b6d54e0cp-1, 0x1.8b4ca4f49f731p-56, 0x1.f42713219f479p-55},
			{0x1.58p+1, 0x1.c12cb48474a24p-2, -0x1.cc1d15d38c71cp-1, -0x1.7eea8e847d17dp-56, -0x1.6b76b64db6c33p-55},
			{0x1.5cp+1, 0x1.a433f17654f04p-2, -0x1.d2e7fb59c6201p-1, -0x1.8273ee47f959dp-56, -0x1.106e2c45a122ep-56},
			{0x1.6p+1, 0x1.86d2239c183fbp-2, -0x1.d93e294faed14p-1, 0x1.f838db9ee6256p-56, 0x1.421d74d654ed8p-56},
			{0x1.64p+1, 0x1.690ea3420861p-2, -0x1.df1e0a323be1p-1, -0x1.5c3804d08d097p-56, -0x1.f8360382131eep-55},
			{0x1.68p+1, 0x1.4af0e1208cd6dp-2, -0x1.e486261109c75p-1, 0x1.4923b3ae7090ap-56, -0x1.e72962145517bp-59},
			{0x1.6cp+1, 0x1.2c80648006a85p-2, -0x1.e97522ec563bcp-1, 0x1.c9458401665b5p-58, 0x1.35dac6006c32ap-55},
			{0x1.7p+1, 0x1.0dc4c95708521p-2, -0x1.ede9c50b7e58fp-1, 0x1.4fefad09e5717p-60, -0x1.739952d0f281fp-57},
			{0x1.74p+1, 0x1.dd8b7cc6c48dbp-3, -0x1.f1e2ef4beb207p-1, 0x1.20505b9f3773bp-57, 0x1.b44f6d483c9bcp-55},
			{0x1.78p+1, 0x1.9f16067cfb738p-3, -0x1.f55fa36858a4p-1, 0x1.4786db3b8ead4p-57, 0x1.b5642982a1298p-55},
			{0x1.7cp+1, 0x1.6038ccdb01312p-3, -0x1.f85f02386603dp-1, -0x1.fe5f02cef39abp-60, -0x1.178460cf1ed29p-58},
			{0x1.8p+1, 0x1.210386db6d55bp-3, -0x1.fae04be85e5d2p-1, 0x1.3c7205d08d063p-57, -0x1.83effc17efb54p-55},
			{0x1.84p+1, 0x1.c30c02f6f2e41p-4, -0x1.fce2e0292cb7bp-1, 0x1.27df80431e208p-61, 0x1.08f56002d0a5ep-56},
			{0x1.88p+1, 0x1.43a0378fadb65p-4, -0x1.fe663e586ef52p-1, 0x1.7317f6e0fc189p-59, 0x1.44a72b25b459cp-55},
			{0x1.8cp+1, 0x1.87c70b94029d7p-5, -0x1.ff6a05a09dbe2p-1, -0x1.fcdc8b319b851p-62, -0x1.0dbce2e0658e1p-55},
			{0x1.921fb54442d18p+1, 0x0p+0, -0x1p+0, 0x1.1a62633145c07p-53, 0x1.377ce858a5d48p-107},
			{0x1.921fb54442d18p+1, 0x0p+0, -0x1p+0, 0x1.1a62633145c07p-53, 0x1.377ce858a5d48p-107},
			{0x1.98p+1, -0x1.77f0dee42925cp-5, -0x1.ff75e87cc04ep-1, -0x1.cc6e70c125987p-59, -0x1.1093c3d953238p-55},
			{0x1.9cp+1, -0x1.3bb9172c9b5d8p-4, -0x1.fe7a0a7a20a48p-1, 0x1.74e861f4eff6cp-59, -0x1.385c8f10b6ed5p-56},
			{0x1.ap+1, -0x1.bb2ad2464a48cp-4, -0x1.fcfe909d7f7f8p-1, -0x1.62baeb29e6797p-58, 0x1.3f803163b746p-55},
			{0x1.a4p+1, -0x1.1d16e27d233cp-3, -0x1.fb03d9c35a13ap-1, 0x1.af43a26adac33p-58, 0x1.1ed7613b89931p-56},
			{0x1.a8p+1, -0x1.5c51179a9d633p-3, -0x1.f88a6496c3517p-1, -0x1.bd29dae986182p-60, 0x1.3d43cd3a4b0f7p-57},
			{0x1.acp+1, -0x1.9b343a429923cp-3, -0x1.f592cf71b9c97p-1, -0x1.418d85d629245p-57, 0x1.8b7251336dee6p-56},
			{0x1.bp+1, -0x1.d9b09200454f7p-3, -0x1.f21dd83591ff9p-1, -0x1.a6111f33eb61cp-58, 0x1.494aa3fd99a7ap-57},
			{0x1.b4p+1, -0x1.0bdb4008811f4p-2, -0x1.ee2c5c1b7f135p-1, 0x1.c7fadfa47ac74p-56, 0x1.1833162040694p-55},
			{0x1.b8p+1, -0x1.2a9b41a5fed1fp-2, -0x1.e9bf577d4599dp-1, 0x1.5ee1f3a1c3d2cp-57, 0x1.d6e9391acc89ap-55},
			{0x1.bcp+1, -0x1.49109e01340b2p-2, -0x1.e4d7e596267d2p-1, 0x1.6999aa9e231c6p-56, -0x1.fbf25c49fbb5ap-55},
			{0x1.cp+1, -0x1.6733b7eba621fp-2, -0x1.df77403c11a5fp-1, -0x1.ae055844cf8c8p-57, 0x1.094dd04296f85p-58},
			{0x1.c4p+1, -0x1.84fd06c708f17p-2, -0x1.d99ebf9132218p-1, -0x1.301034b191101p-57, 0x1.f7d3698e47beap-57},
			{0x1.c8p+1, -0x1.a26518675c6p-2, -0x1.d34fd9ade7622p-1, 0x1.aba1272dd6db8p-56, 0x1.e93a474b00113p-56},
			{0x1.ccp+1, -0x1.bf6492ef6d71ep-2, -0x1.cc8c22434119ep-1, 0x1.3cf40fc46e3b1p-57, -0x1.b225bfa32bdaap-55},
			{0x1.dp+1, -0x1.dbf436a743c91p-2, -0x1.c5554a3615112p-1, -0x1.28c5b433b8062p-56, 0x1.39d87639a31a8p-58},
			{0x1.d4p+1, -0x1.f80cdfcc05f91p-2, -0x1.bdad1f32c831ep-1, -0x1.874f2a047d009p-56, -0x1.9c2ff5dd5723bp-55},
			{0x1.d8p+1, -0x1.09d3c42c705c2p-1, -0x1.b5958b39e5d69p-1, -0x1.b758d2b662c18p-56, 0x1.e9b5878af2346p-56},
			{0x1.dcp+1, -0x1.175ea4e43f5bcp-1, -0x1.ad109425a2341p-1, -0x1.ee921ee02c7fdp-57, 0x1.5779694d7752ap-55},
			{0x1.ep+1, -0x1.24a3af6750621p-1, -0x1.a4205b28667f7p-1, -0x1.a3d145c0f88eap-55, 0x1.431eff5650152p-55},
			{0x1.e4p+1, -0x1.319f9284b3e88p-1, -0x1.9ac71c44872a6p-1, 0x1.57c0837231309p-55, 0x1.5bb621991534fp-61},
			{0x1.e8p+1, -0x1.3e4f0f54f24aap-1, -0x1.91072dbd4648dp-1, 0x1.58c931643b365p-55, -0x1.ea865c0f57ea9p-58},
			{0x1.ecp+1, -0x1.4aaefa09c1509p-1, -0x1.86e2ff8145dep-1, 0x1.b53f2c50903ep-55, 0x1.39f6c59fb1358p-56},
			{0x1.fp+1, -0x1.56bc3ab8f386fp-1, -0x1.7c5d1a8e8f73ep-1, 0x1.1ff11e3bc3a75p-56, 0x1.b79e386300bd8p-57},
			{0x1.f4p+1, -0x1.6273ce226eaa8p-1, -0x1.7178205057fa1p-1, -0x1.d62d9b9afe29cp-55, 0x1.0b622467e57cdp-56},
			{0x1.f8p+1, -0x1.6dd2c670f7aa7p-1, -0x1.6636c9f6a87a7p-1, -0x1.8b88cd0857facp-59, 0x1.72233bab9ac71p-55},
			{0x1.fcp+1, -0x1.78d64bf5a40f2p-1, -0x1.5a9be7c815b86p-1, -0x1.14c27294a56bbp-55, 0x1.9f010f4932d68p-58},
			{0x1p+2, -0x1.837b9dddc1eaep-1, -0x1.4eaa606db24c1p-1, -0x1.c33a601568391p-55, 0x1.dcc92f1e91c23p-56},
			{0x1.02p+2, -0x1.8dc012e308da8p-1, -0x1.42653039683bdp-1, -0x1.23df097cdf1f7p-55, 0x1.927989e55f743p-56},
			{0x1.04p+2, -0x1.97a119f5e80b1p-1, -0x1.35cf6866e87ccp-1, -0x1.cef90592bd9fap-56, -0x1.8370bc948531cp-55},
			{0x1.06p+2, -0x1.a11c3ae1c6b22p-1, -0x1.28ec2e57601dap-1, 0x1.7d14243174c4fp-56, 0x1.417e34817b706p-55},
			{0x1.08p+2, -0x1.aa2f16eb0de8ep-1, -0x1.1bbebac8242cfp-1, -0x1.1dd9f61b65589p-55, -0x1.c0a23f5f8c602p-55},
			{0x1.0ap+2, -0x1.b2d76966d4693p-1, -0x1.0e4a590486affp-1, 0x1.2c202bd6698aap-57, 0x1.f9de022d1f39p-55},
			{0x1.0cp+2, -0x1.bb13084c06416p-1, -0x1.009266130831cp-1, -0x1.f1ca1e9acbf15p-58, 0x1.de3d6ea2c408cp-55},
			{0x1.0ep+2, -0x1.c2dfe4bde436dp-1, -0x1.e5349fbc353f9p-2, 0x1.1d83d6b53dcd1p-55, -0x1.9d4ad3374d7fep-56},
			{0x1.1p+2, -0x1.ca3c0b8fb837p-1, -0x1.c8cb28b1567f5p-2, -0x1.e68ed72ce9a5p-56, 0x1.b5b968bf67b0fp-56},
			{0x1.12p+2, -0x1.d125a5c19debep-1, -0x1.abef813d5537p-2, 0x1.9088f8fb9afdp-56, 0x1.2979b83d4938cp-56},
			{0x1.14p+2, -0x1.d79af8f640408p-1, -0x1.8ea8e02394848p-2, -0x1.4f0d9923a62bfp-56, 0x1.8a41949b9038fp-56},
			{0x1.16p+2, -0x1.dd9a67e16e68fp-1, -0x1.70fe96e552547p-2, -0x1.020d32f60f384p-56, 0x1.845e92045b5c6p-56},
			{0x1.18p+2, -0x1.e32272af6cc72p-1, -0x1.52f80fed50d4cp-2, -0x1.f18d5062373bep-59, 0x1.38baf362bdb77p-56},
			{0x1.1ap+2, -0x1.e831b764e7da2p-1, -0x1.349cccb545a74p-2, -0x1.58574b3357935p-56, 0x1.088da28afcb16p-59},
			{0x1.1cp+2, -0x1.ecc6f237713b1p-1, -0x1.15f463e585762p-2, -0x1.bb7f21cacee84p-55, -0x1.63ca02a7b5eabp-56},
			{0x1.1ep+2, -0x1.f0e0fdde70891p-1, -0x1.ee0cfedec7f9ep-3, 0x1.874d2e30ba98p-55, 0x1.09b27056aeabp-57},
			{0x1.2p+2, -0x1.f47ed3dc7408p-1, -0x1.afb5b54583d6ap-3, -0x1.aa12d810cd22dp-55, -0x1.7e647bd8c49e1p-57},
			{0x1.22p+2, -0x1.f79f8cc0ce9f9p-1, -0x1.70f2807e86784p-3, 0x1.f6b5dece533b3p-56, 0x1.e289651a96071p-57},
			{0x1.24p+2, -0x1.fa42606172d14p-1, -0x1.31d31103535f6p-3, 0x1.b1c599b1c3f3ep-58, -0x1.c484446cf4364p-57},
			{0x1.26p+2, -0x1.fc66a60cfc317p-1, -0x1.e4ce5cb740451p-4, 0x1.73f4fa103bae6p-55, -0x1.1cdb1925e6023p-58},
			{0x1.28p+2, -0x1.fe0bd4b4dadf3p-1, -0x1.657d66570f13fp-4, 0x1.7de6e0130063bp-56, 0x1.30e373dcbd0c1p-59},
			{0x1.2ap+2, -0x1.ff31830f9671cp-1, -0x1.cba624f3d6b29p-5, 0x1.d45f40c06fd15p-55, -0x1.db6c9e7132166p-61},
			{0x1.2d97c7f3321d2p+2, -0x1p+0, 0x0p+0, 0x1.5e6c8563ba8f1p-106, -0x1.a79394c9e8a0ap-53},
			{0x1.2d97c7f3321d2p+2, -0x1p+0, 0x0p+0, 0x1.5e6c8563ba8f1p-106, -0x1.a79394c9e8a0ap-53},
			{0x1.3p+2, -0x1.ffa34def8e46p-1, 0x1.34096e1d37b74p-5, 0x1.8ee1bbc6b3e34p-55, 0x1.c01fe2c77b1a2p-60},
			{0x1.32p+2, -0x1.fec95c8e9ed6ep-1, 0x1.19d4f60d33449p-4, -0x1.3c4fd02fca14ep-59, 0x1.615e7f98a9746p-61},
			{0x1.34p+2, -0x1.fd6fbb7f928eap-1, 0x1.995ec1460adc7p-4, 0x1.bef5a6703eb7dp-55, 0x1.4a127169aa55bp-60},
			{0x1.36p+2, -0x1.fb96c128e05d5p-1, 0x1.0c411b783008cp-3, 0x1.aa6db3e8b774p-57, 0x1.e42685951025p-57},
			{0x1.38p+2, -0x1.f93ee3c6a751bp-1, 0x1.4b8fc76c25c0fp-3, 0x1.5bdd5c926920ep-59, -0x1.c8a206a3a1cd5p-60},
			{0x1.3ap+2, -0x1.f668b94d202edp-1, 0x1.8a8b912851ca7p-3, -0x1.dabdf23a0b60cp-57, 0x1.15e8fbbc700d4p-57},
			{0x1.3cp+2, -0x1.f314f7432125fp-1, 0x1.c924ba0e3ec98p-3, 0x1.735a3c0f8f678p-56, -0x1.4d82c9361d0dbp-59},
			{0x1.3ep+2, -0x1.ef447294bd12dp-1, 0x1.03a5ce1394b9p-2, -0x1.ec3a268e8a1dap-55, -0x1.9cd852b5d4f3p-56},
			{0x1.4p+2, -0x1.eaf81f5e09933p-1, 0x1.22785706b4ad9p-2, -0x1.135789f2ab1dep-56, 0x1.4f99f75a35ee6p-56},
			{0x1.42p+2, -0x1.e63110ae19467p-1, 0x1.410243675ad98p-2, -0x1.f867bfe85c09p-55, 0x1.7dcd2215876a8p-57},
			{0x1.44p+2, -0x1.e0f0784239781p-1, 0x1.5f3bf0e326a23p-2, -0x1.8071e93982f5bp-56, 0x1.71c99cf4d3fe4p-59},
			{0x1.46p+2, -0x1.db37a6398463bp-1, 0x1.7d1dd13705a6p-2, 0x1.694f246dcd311p-56, 0x1.8146048002e7cp-57},
			{0x1.48p+2, -0x1.d50808c0db2ecp-1, 0x1.9aa06c12ba6ep-2, -0x1.9ae2bcb961f36p-55, -0x1.376d02dcbc1c4p-58},
			{0x1.4ap+2, -0x1.ce632bb75c98ap-1, 0x1.b7bc60f6e6878p-2, -0x1.c057b03b0b032p-56, -0x1.fa8a75a74147dp-57},
			{0x1.4cp+2, -0x1.c74ab84b6f427p-1, 0x1.d46a690d2085ep-2, 0x1.0d9cdb4863762p-56, -0x1.ea60b355026dcp-56},
			{0x1.4ep+2, -0x1.bfc07490784c7p-1, 0x1.f0a358f99fe92p-2, 0x1.70f5b3863a5b3p-58, -0x1.ec251f916f807p-58},
			{0x1.5p+2, -0x1.b7c6430d58da3p-1, 0x1.0630115305409p-1, -0x1.d1f0fb024eeddp-56, -0x1.8446a422a489p-55},
			{0x1.52p+2, -0x1.af5e2243ceddap-1, 0x1.13cceb82784dep-1, 0x1.9f797f0d37a93p-55, -0x1.2cb9768841a6dp-58},
			{0x1.54p+2, -0x1.a68a2c30d75p-1, 0x1.2124d3e6c3915p-1, 0x1.97617296ee5b6p-56, 0x1.8e8e013cdf80bp-56},
			{0x1.56p+2, -0x1.9d4c95c631c04p-1, 0x1.2e347497985d5p-1, -0x1.f39eff20f579fp-56, 0x1.7fe831597eb6p-59},
			{0x1.58p+2, -0x1.93a7ae5d26d43p-1, 0x1.3af889be34831p-1, -0x1.f54bae5b67806p-55, 0x1.02c3b9cde792fp-55},
			{0x1.5ap+2, -0x1.899ddf22b50adp-1, 0x1.476de26653a8dp-1, 0x1.2460dcc8461e8p-55, -0x1.1d00fb783f76fp-56},
			{0x1.5cp+2, -0x1.7f31aa7d48b36p-1, 0x1.5391614a68198p-1, 0x1.29a65fbfd3c7fp-55, -0x1.8859d4548e4cep-55},
			{0x1.5ep+2, -0x1.7465ab6c25ab2p-1, 0x1.5f5ffd9ae8015p-1, 0x1.16bfea353b2d2p-55, -0x1.081ac33c699e4p-64},
			{0x1.6p+2, -0x1.693c94e0ab057p-1, 0x1.6ad6c3c07d448p-1, 0x1.49447d34a5e8bp-56, 0x1.598876a8e32fap-57},
			{0x1.62p+2, -0x1.5db931119a4d5p-1, 0x1.75f2d618e7655p-1, -0x1.0aa4c344cc48bp-55, 0x1.ccb8f7015f1cep-56},
			{0x1.64p+2, -0x1.51de60c88d8d5p-1, 0x1.80b16dae60422p-1, -0x1.0059e637ea09ep-55, -0x1.4f6e10ad60772p-55},
			{0x1.66p+2, -0x1.45af1aa9c8bf5p-1, 0x1.8b0fdae955d2dp-1, 0x1.ba6d4138bc9d4p-55, 0x1.ca3baaa5129b8p-55},
			{0x1.68p+2, -0x1.392e6a7694aeep-1, 0x1.950b863c4c78fp-1, -0x1.95f942692d022p-55, 0x1.3f8f56c0be6c3p-55},
			{0x1.6ap+2, -0x1.2c5f704a52b72p-1, 0x1.9ea1f0c9bee98p-1, -0x1.92652b653b5dep-55, -0x1.517b711ce09c6p-57},
			{0x1.6cp+2, -0x1.1f455fd27a14cp-1, 0x1.a7d0b503d23aap-1, 0x1.5ca2660333767p-55, 0x1.2c45369bea12dp-55},
			{0x1.6ep+2, -0x1.11e37f81b0cd2p-1, 0x1.b0958745b6287p-1, 0x1.4676a38e2411cp-55, -0x1.d5f31f13de584p-56},
			{0x1.7p+2, -0x1.043d27be3362fp-1, 0x1.b8ee36668b394p-1, 0x1.d158d9ba1561p-55, 0x1.af7d24d007659p-58},
			{0x1.72p+2, -0x1.ecab84177f794p-2, 0x1.c0d8ac45aa09ap-1, -0x1.47f7f42138843p-56, 0x1.903a6facd14d3p-57},
			{0x1.74p+2, -0x1.d06190627183ap-2, 0x1.c852ee5028addp-1, -0x1.73aa1fc99e567p-59, 0x1.4ad9934dea1d4p-55},
			{0x1.76p+2, -0x1.b3a386b472894p-2, 0x1.cf5b1dff7cc9p-1, 0x1.b6f00b43b36d7p-57, -0x1.1350dab673b92p-55},
			{0x1.78p+2, -0x1.967896699ba4p-2, 0x1.d5ef79511ab1ap-1, -0x1.70ab20aec781ap-56, 0x1.2dfc46301a391p-56},
			{0x1.7ap+2, -0x1.78e80a171bf1ap-2, 0x1.dc0e5b36f3bcbp-1, 0x1.eeb5477895c74p-58, -0x1.fc5e0f7a3ba1ap-59},
			{0x1.7cp+2, -0x1.5af945b89d004p-2, 0x1.e1b63c00b78fbp-1, -0x1.acdb489968261p-56, -0x1.800484b478b49p-55},
			{0x1.7ep+2, -0x1.3cb3c4d74dbf1p-2, 0x1.e6e5b1bdbe2a9p-1, 0x1.b2cea344f339ep-57, 0x1.e4a06856428c5p-56},
			{0x1.8p+2, -0x1.1e1f18ab0a2cp-2, 0x1.eb9b7097822f5p-1, -0x1.d31220a227a51p-57, 0x1.eba78f38003a5p-55},
			{0x1.82p+2, -0x1.fe85cc6c2ee85p-3, 0x1.efd64b2494c8bp-1, 0x1.4087966030b5ep-58, 0x1.3bf75f2ae6fffp-57},
			{0x1.84p+2, -0x1.c04dc8b7db26ap-3, 0x1.f39532b3f674p-1, 0x1.9217dce7b1174p-59, 0x1.bc63dcb8d2539p-56},
			{0x1.86p+2, -0x1.81a5b3e7117eap-3, 0x1.f6d73790c1d85p-1, 0x1.b02339cdbf05fp-59, 0x1.23dcf01bda513p-58},
			{0x1.88p+2, -0x1.429d37ab7c0e8p-3, 0x1.f99b893e17bffp-1, -0x1.e030684183a45p-58, 0x1.b99fa422abae7p-55},
			{0x1.8ap+2, -0x1.034415d01f1eap-3, 0x1.fbe176ab3d3a8p-1, -0x1.775114d160a59p-57, 0x1.3b39400fec57ep-55},
			{0x1.8cp+2, -0x1.87544891f6c54p-4, 0x1.fda86e5fdedf6p-1, -0x1.64d078c0b93p-59, 0x1.f0b4259d6c287p-58},
			{0x1.8ep+2, -0x1.07be927b4c2c9p-4, 0x1.feeffea06e20bp-1, 0x1.f3172c408c1c3p-58, -0x1.8ef1656371bf5p-58},
			{0x1.921fb54442d18p+2, 0x0p+0, 0x1p+0, -0x1.1a62633145c07p-52, -0x1.377ce858a5d48p-105},
			{0x1.921fb54442d18p+2, 0x0p+0, 0x1p+0, -0x1.1a62633145c07p-52, -0x1.377ce858a5d48p-105},
			{0x1.921fb54442d18p+2, 0x0p+0, 0x1p+0, -0x1.1a62633145c07p-52, -0x1.377ce858a5d48p-105},
			{0x1.96p+2, 0x1.efd7bb4f28f3ap-5, 0x1.ff0fae9ac8036p-1, 0x1.039003d8adb62p-60, -0x1.0db202b510267p-55},
			{0x1.98p+2, 0x1.778b79b464bd9p-4, 0x1.fdd7ec705ce19p-1, 0x1.6fd44cf1f7e3p-58, 0x1.6a37ff4a0b312p-55},
			{0x1.9ap+2, 0x1.f6cd34d77db39p-4, 0x1.fc20b6f29a8fp-1, 0x1.d2ef1a12bcfc8p-59, -0x1.4f8fbd79ea105p-55},
			{0x1.9cp+2, 0x1.3ac89fa5e1129p-3, 0x1.f9ea7bec96e46p-1, -0x1.a54435d89103bp-58, -0x1.aaa3f5357704fp-55},
			{0x1.9ep+2, 0x1.79dbf45bcc7dep-3, 0x1.f735c8ea206f9p-1, -0x1.069d94fdd2265p-59, -0x1.ae278b730c0e6p-55},
			{0x1.ap+2, 0x1.b890d40c6cb3cp-3, 0x1.f4034b145c3c8p-1, 0x1.130c2003774fbp-57, 0x1.7d1125441718dp-57},
			{0x1.a2p+2, 0x1.f6d791d370aecp-3, 0x1.f053cf067c72fp-1, -0x1.00a4b3890a217p-58, 0x1.1e9de9cc2b551p-55},
			{0x1.a4p+2, 0x1.1a504e2a377cep-2, 0x1.ec28409a9a9a9p-1, -0x1.98ca78d80d1cep-56, 0x1.8e7daf99fd6fcp-56},
			{0x1.a6p+2, 0x1.38ee40cf94045p-2, 0x1.e781aaaec24f2p-1, 0x1.3fe6c0cd26b2bp-56, 0x1.9334c646bc305p-60},
			{0x1.a8p+2, 0x1.573df985f6d87p-2, 0x1.e26136e23b216p-1, 0x1.6311fb9541b36p-56, -0x1.ad2e8285ba8f7p-55},
			{0x1.aap+2, 0x1.7537e4879c55fp-2, 0x1.dcc82d4b2251ep-1, -0x1.d13558f2359dap-57, 0x1.ce30ef173b022p-56},
			{0x1.acp+2, 0x1.92d48381bba22p-2, 0x1.d6b7f42466ff7p-1, -0x1.d7d3ef0d1e10cp-56, -0x1.3f860e24794f2p-55},
			{0x1.aep+2, 0x1.b00c6f74115f9p-2, 0x1.d0320f743d488p-1, -0x1.448b3d92ebd09p-61, -0x1.6f40558627facp-55},
			{0x1.bp+2, 0x1.ccd85a8a95e06p-2, 0x1.c93820ab1ec3dp-1, -0x1.86d9688911fafp-59, -0x1.a2e48c03ab27ep-56},
			{0x1.b2p+2, 0x1.e93111f0e86afp-2, 0x1.c1cbe63b708e8p-1, 0x1.521f97b3983c8p-58, -0x1.814d5d19e03d6p-55},
			{0x1.b4p+2, 0x1.0287bfcf7d5cap-1, 0x1.b9ef3b29e905fp-1, -0x1.4d66707d80db6p-55, -0x1.9cd535a48e92p-56},
			{0x1.b6p+2, 0x1.1036560f44c4dp-1, 0x1.b1a41696d113ap-1, -0x1.e80bef8d8d576p-55, 0x1.0469d26f3ad6ap-56},
			{0x1.b8p+2, 0x1.1da0e0247872ep-1, 0x1.a8ec8b403eb9cp-1, 0x1.bfe9082d8adebp-55, -0x1.672536c565c95p-57},
			{0x1.bap+2, 0x1.2ac4037e7656bp-1, 0x1.9fcac6fd68513p-1, -0x1.c7761a8bb65c8p-55, 0x1.cc33b47cd9bb3p-58},
			{0x1.bcp+2, 0x1.379c7765ebfa6p-1, 0x1.9641123331a3ep-1, -0x1.963ebe35a9f7ep-55, -0x1.d72fa09480195p-57},
			{0x1.bep+2, 0x1.442705cefff69p-1, 0x1.8c51cf4215beep-1, 0x1.578ae1bdc2b1ep-58, -0x1.5981c12fa4d19p-55},
			{0x1.cp+2, 0x1.50608c26d0a08p-1, 0x1.81ff79ed92017p-1, 0x1.0eea221047ebcp-55, 0x1.57deb462d4cebp-55},
			{0x1.c2p+2, 0x1.5c45fc1c14946p-1, 0x1.774ca6bd388d9p-1, 0x1.000118c40a6cp-55, -0x1.c18a1a402ac1ep-55},
			{0x1.c4p+2, 0x1.67d45c62aaf4ap-1, 0x1.6c3c025791d3ap-1, 0x1.cc872cf308eccp-56, 0x1.cca5685ab9751p-60},
			{0x1.c6p+2, 0x1.7308c971ea7b3p-1, 0x1.60d050d6f681bp-1, -0x1.6d5c3addb69ecp-55, 0x1.18ba40002f6p-58},
			{0x1.c8p+2, 0x1.7de0763d7fc9ap-1, 0x1.550c6d188c9d1p-1, 0x1.2d3ad7c6f434p-57, -0x1.8f6468a9b7234p-55},
			{0x1.cap+2, 0x1.8858ace8acc24p-1, 0x1.48f3480594075p-1, 0x1.266a2826bd3bbp-56, -0x1.cc61e9a376792p-55},
			{0x1.ccp+2, 0x1.926ecf73bc1a4p-1, 0x1.3c87e7d7301a4p-1, 0x1.7c758c3c4c195p-57, -0x1.d52c23744514dp-55},
			{0x1.cep+2, 0x1.9c2058637dc9dp-1, 0x1.2fcd6754dd674p-1, 0x1.899fea5541d2p-57, -0x1.03c45b38b0f48p-58},
			{0x1.dp+2, 0x1.a56adb62a27b9p-1, 0x1.22c6f50dc3fbep-1, -0x1.b920339be823dp-55, 0x1.8391b71091b66p-55},
			{0x1.d2p+2, 0x1.ae4c05dccda52p-1, 0x1.1577d28d17d5ep-1, 0x1.43f8c81223ff1p-56, -0x1.d1437fa7ba7a9p-59},
			{0x1.d4p+2, 0x1.b6c19f933785ep-1, 0x1.07e35389ba6d6p-1, -0x1.a11c5535b6bc9p-58, 0x1.49154c6ae0ee2p-55},
			{0x1.d6p+2, 0x1.bec98b2ab9e2dp-1, 0x1.f419ba22a2d8ep-2, 0x1.3cae55770389fp-55, -0x1.7f507057f009fp-56},
			{0x1.d8p+2, 0x1.c661c6b323febp-1, 0x1.d7efc95e0f97ep-2, 0x1.04de1b2eb9c02p-55, 0x1.7f42401ff088fp-56},
			{0x1.dap+2, 0x1.cd886c27b3f8cp-1, 0x1.bb4fdf1c5f4bdp-2, -0x1.00b79e2f423b1p-55, 0x1.1171727c1996bp-56},
			{0x1.dcp+2, 0x1.d43bb1e895753p-1, 0x1.9e412331f8247p-2, 0x1.41d2da5b37a68p-56, 0x1.9c8b59ff17d6p-56},
			{0x1.dep+2, 0x1.da79eb2d47305p-1, 0x1.80cad92716be6p-2, 0x1.5dcbdaf1c08a9p-55, -0x1.8a08682d9ecfbp-56},
			{0x1.ep+2, 0x1.e041886fcae3p-1, 0x1.62f45e66f5c2fp-2, -0x1.6a580d5f1e13ap-55, -0x1.f77311f798ea2p-57},
			{0x1.e2p+2, 0x1.e59117d084ad7p-1, 0x1.44c528687cebap-2, 0x1.e236f9d419574p-57, -0x1.a5e7541cf0746p-65},
			{0x1.e4p+2, 0x1.ea674572b1116p-1, 0x1.2644c2d0ed39ep-2, -0x1.806d4bd3fdf9fp-55, -0x1.f64647418b1eap-58},
			{0x1.e6p+2, 0x1.eec2dbd15a5d6p-1, 0x1.077acd9101b63p-2, -0x1.51df0cb6573b6p-55, 0x1.5a135d1c3c8f5p-56},
			{0x1.e8p+2, 0x1.f2a2c40cb84dep-1, 0x1.d0ddf5f9fad83p-3, 0x1.31a9ef5a067f8p-55, 0x1.423e268b4cd7cp-57},
			{0x1.eap+2, 0x1.f606062fe68b7p-1, 0x1.92521bc041385p-3, 0x1.e287e85951d92p-59, 0x1.48cc7306ace63p-58},
			{0x1.ecp+2, 0x1.f8ebc96ee099p-1, 0x1.5361af18008a2p-3, -0x1.5fd9a7047951bp-55, -0x1.0dd08bafdf559p-57},
			{0x1.eep+2, 0x1.fb53545cb3b41p-1, 0x1.141c6bc878553p-3, 0x1.659bf3153b40ap-55, 0x1.d5011fbd55cc6p-57},
			{0x1.fp+2, 0x1.fd3c0d19d91a6p-1, 0x1.a924459c41abdp-4, 0x1.3427d9ae92e3ep-57, 0x1.3ac1e7301a6fp-58},
			{0x1.f2p+2, 0x1.fea5797aad1e1p-1, 0x1.29a56ccd01ebp-4, 0x1.dab0694abff31p-57, 0x1.799b9497c8255p-58},
			{0x1.f4p+2, 0x1.ff8f3f25f96cp-1, 0x1.53b8585ed0586p-5, -0x1.be7e1dce23c2ap-55, -0x1.0be4cc038c824p-59},
			{0x1.f6a7a2955385ep+2, 0x1p+0, 0x0p+0, -0x1.e6b32b0a831cp-105, 0x1.60fafbfd97309p-52},
			{0x1.f6a7a2955385ep+2, 0x1p+0, 0x0p+0, -0x1.e6b32b0a831cp-105, 0x1.60fafbfd97309p-52},
			{0x1.fap+2, 0x1.ff4cff61695b4p-1, -0x1.abfccde40ffep-5, 0x1.cd79ddf43c8d4p-58, 0x1.e4f9a3bd27cedp-59},
			{0x1.fcp+2, 0x1.fe372199e365cp-1, -0x1.55b194253924fp-4, 0x1.656e08ae539dcp-55, 0x1.38580dc84a3a8p-60},
			{0x1.fep+2, 0x1.fca1b8b23ace5p-1, -0x1.d50f56baf4a0ep-4, 0x1.2b333b7eb67e9p-56, -0x1.66d6c32020ed2p-62},
			{0x1p+3, 0x1.fa8d2a028cf7bp-1, -0x1.29fbebf632f94p-3, -0x1.609d4f58faf73p-57, 0x1.c26dc0d12a084p-57},
		};
		// clang-format on

		// Separate the centers so the displacement and coefficient loads can run in parallel.
		struct Row
		{
			double sin_hi;
			double cos_hi;
			double sin_lo;
			double cos_lo;
		};

		struct Grid
		{
			// Put the rows first to preserve their alignment.
			Row values[513]{};
			double center[513]{};

			constexpr Grid()
			{
				for (unsigned j = 0; j <= 256; ++j)
				{
					const auto & p	= CENTERS[j];
					center[256 - j] = -p.center;
					center[256 + j] = p.center;
					values[256 - j] = {-p.sin_hi, p.cos_hi, -p.sin_lo, p.cos_lo};
					values[256 + j] = {p.sin_hi, p.cos_hi, p.sin_lo, p.cos_lo};
				}
			}
		};

		alignas(64) inline constexpr Grid GRID{};
	} // namespace sincos_double_data

CCM_END_INTERNAL_NAMESPACE

/// \endcond
