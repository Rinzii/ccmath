CCM_BEGIN_NAMESPACE

	namespace ext
	{
		namespace AR = AlignmentRounding;
		using ::ccm::ext::abs_diff;
		using ::ccm::ext::align;
		using ::ccm::ext::align_down;
		using ::ccm::ext::align_up;
		using ::ccm::ext::approximately;
		using ::ccm::ext::ceil_div;
		using ::ccm::ext::clamp;
		using ::ccm::ext::cubic;
		using ::ccm::ext::degrees;
		using ::ccm::ext::delta_angle;
		using ::ccm::ext::fract;
		using ::ccm::ext::inverse_lerp;
		using ::ccm::ext::is_power_of_two;
		using ::ccm::ext::ispow2;
		using ::ccm::ext::lerp_angle;
		using ::ccm::ext::lerp_smooth;
		using ::ccm::ext::move_towards;
		using ::ccm::ext::move_towards_angle;
		using ::ccm::ext::normalize;
		using ::ccm::ext::ping_pong;
		using ::ccm::ext::radians;
		using ::ccm::ext::rcp;
		using ::ccm::ext::remap;
		using ::ccm::ext::repeat;
		using ::ccm::ext::saturate;
		using ::ccm::ext::sign;
		using ::ccm::ext::smoothstep;
		using ::ccm::ext::step;
		using ::ccm::ext::unlerp;
	} // namespace ext

	namespace ext::AlignmentRounding
	{
		using ::ccm::ext::AlignmentRounding::Direction;
	} // namespace ext::AlignmentRounding

	namespace ext::batch
	{
		using ::ccm::ext::batch::fmod;
		using ::ccm::ext::batch::remainder;
		using ::ccm::ext::batch::remquo;
		using ::ccm::ext::batch::sqrt;
	} // namespace ext::batch

	namespace ext::unsafe
	{
		using ::ccm::ext::unsafe::normalize;
		using ::ccm::ext::unsafe::remap;
		using ::ccm::ext::unsafe::repeat;
		using ::ccm::ext::unsafe::unlerp;
	} // namespace ext::unsafe

CCM_END_NAMESPACE
