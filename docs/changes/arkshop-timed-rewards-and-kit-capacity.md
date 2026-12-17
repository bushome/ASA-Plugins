# ArkShop: stacked timed rewards and kit-purchase capacity

**Plugin:** ArkShop · **Category:** bug fixes · **Released:** [1.83, 17 December 2026](https://github.com/bushome/ASA-Plugins/releases/tag/ArkShop-v1.83)

## Problems and changes

- When stacked timed rewards are enabled, adding the point awards for several matching permission groups can exceed the point type's integer range. The combined reward is now checked before crediting points; an unrepresentable total is refused without changing the balance.
- A kit purchase could charge points even though the full number of uses could not be credited. Capacity is checked before deducting points. A purchase that cannot fit is refused, without consuming points.

## Server-owner impact

The normal reward and purchase paths remain unchanged. No configuration change is required for these safety checks. Review the timed-reward values in your existing config if awards are refused.

## Testing

ASA live test-server checks (16 December 2026): a normal stacked award of 30 points was delivered; setting two rewards whose combined value exceeded the integer range produced no award and left the balance unchanged. Restoring valid values resumed awards. At the kit-use limit, the first purchase filled the remaining capacity and the second was refused without reducing points. See [TESTING.md](../../TESTING.md#timed-rewards-and-kit-capacity-16-december-2026).
