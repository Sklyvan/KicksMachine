window.BENCHMARK_DATA = {
  "lastUpdate": 1796747820532,
  "repoUrl": "https://github.com/Sklyvan/KicksMachine",
  "entries": {
    "Benchmark": [
      {
        "commit": {
          "author": {
            "email": "37016233+Sklyvan@users.noreply.github.com",
            "name": "Sklyvan",
            "username": "Sklyvan"
          },
          "committer": {
            "email": "noreply@github.com",
            "name": "GitHub",
            "username": "web-flow"
          },
          "distinct": true,
          "id": "4a7aa2dc54f21f2717e3dc0faf6179da536610f053c97264e86134f649a8658f",
          "message": "Merge pull request #1 from Sklyvan/chore/harness\n\nchore(harness): agents, skills, policy hooks and settings",
          "timestamp": "2026-12-03T08:08:52+01:00",
          "tree_id": "45229399440300058b88679d48c5a0e6df7d2b5afb48f51b35e7a4adb2252074",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/4a7aa2dc54f21f2717e3dc0faf6179da536610f053c97264e86134f649a8658f"
        },
        "date": 1796281779094,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 778.3031316856471,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 778.1740242199711 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 778.1529318180258,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 778.080505537662 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 0.29270111814477867,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3537671775727278 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.00037607598662856115,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004546119075708524 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 3497.8150756123237,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3494.8396532051133 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 3483.6591145770567,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3481.9679513689944 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 29.626953884827195,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 25.208145153598448 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.008470131566243745,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007212961868073142 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 2.93413052384929,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.9332617581589937 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 2.92866067782409,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.927768581589958 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.014104843208568705,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.014544219114298082 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.004807162835436693,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.004958377503761031 ms\nthreads: 1"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "email": "37016233+Sklyvan@users.noreply.github.com",
            "name": "Sklyvan",
            "username": "Sklyvan"
          },
          "committer": {
            "email": "noreply@github.com",
            "name": "GitHub",
            "username": "web-flow"
          },
          "distinct": true,
          "id": "8c6fe98ea0775916c5b24c861c9b68a72c57473a000907e69a60c8d8fb091434",
          "message": "Merge pull request #3 from Sklyvan/feat/dsp-oversampling\n\nfeat(dsp): oversampling, second-order ADAA and nonlinear stage grouping",
          "timestamp": "2026-12-04T20:51:19+01:00",
          "tree_id": "d54c0685485b5945d1f4c044de9955632b3d2921b47ec6386740e5f24d4929fa",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/8c6fe98ea0775916c5b24c861c9b68a72c57473a000907e69a60c8d8fb091434"
        },
        "date": 1796414004706,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 670.059432645952,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 669.8002140272995 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 669.6585050030556,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 669.4098823614919 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 0.6769512202221584,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.648906965994116 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.0010102853377483125,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000968806746257128 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 2639.3150328463876,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2638.823101208868 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 2630.392979272264,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2629.9446073431927 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 24.110100827357762,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 23.96890457883244 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.009134984087654006,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00908317975837489 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 823.2216123631049,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 823.0726084236063 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 825.4900836721039,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 825.3731209895698 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 4.0029577470519975,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.0834155251564 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.0048625518170754495,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0049611850562943415 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 5584.746085199788,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5584.390498536521 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 5591.642076546161,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5591.240869177907 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 10.888006873607003,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10.91491013985643 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.001949597476322417,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0019545392004224737 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 930.8449411934138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 930.7727252152035 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 934.2086097058473,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 934.1235349791775 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 20.29880947877026,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.273135952755855 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.02180686447384636,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.021780973382163206 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 5848.665933082542,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5848.294113650289 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 5833.1042540145245,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5832.839202558711 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 45.30327712021456,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 45.30609284794449 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0077459163574311795,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007746890284159478 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1585.3621834189366,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1585.238516394832 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1584.9203476494138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1584.8020317173664 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 3.2382879123253296,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.1971381848849756 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.0020426171042769235,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0020168183852584814 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1184.017270180847,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1183.9041322174169 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1183.9113862349705,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1183.784720188878 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 0.4989864871717531,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4779807728782024 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.00042143514266100004,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004037326670893181 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 3342.2688582321944,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3341.9691106646715 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 3342.07950429704,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3341.7159442835327 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 1.4458917897507226,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4158586619188078 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.0004326078634246945,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004236600085262946 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 7923.0239763632635,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7922.275393096888 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 7922.451668044057,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7921.641407337779 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 3.331369878594009,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.114052569478645 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.0004204669692446314,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003930755262802513 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 14052.54787389888,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14051.157502056867 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 14050.368129552526,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14048.907691690281 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 9.135709427354026,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.263280366746196 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.0006501105357785429,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006592538988613711 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 26292.24526742794,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26289.8602088342 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 26292.654785155995,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26289.586651142046 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 1.1322802810002903,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.956588860198963 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.00004306518022646823,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00003638622847745382 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 32275.199787910864,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 32272.15428097201 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 32279.887731108138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 32276.68094425769 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 10.49656758821192,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10.202321892493966 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0003252208400625783,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003161338968470835 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 9531.589596790687,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9530.651235466099 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 9529.456109335746,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9528.405983545239 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 8.694668693986454,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.694980119917695 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.0009121950337553321,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000912317522181627 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 20278.471675197354,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20276.390318382917 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 20276.02845493198,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20273.548451461837 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 12.42106364273156,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.915643021345447 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0006125246439515357,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005876609610608318 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 46168.54511174125,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46163.87681455607 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 46168.274507219154,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46163.52277671576 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 27.513980075159417,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26.647858772857557 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.0005959464394766526,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005772448202282514 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 207.77184908216344,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 207.75158783304852 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 207.76790667963027,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 207.73903558589512 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.13663054917843917,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.13376467198820619 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0006575989470277494,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000643868349616182 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 423.52765573316873,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 423.488198006938 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 421.7256222969289,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 421.6913870018915 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 3.9041557946381396,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.8985836924692223 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.009218183846529823,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009205885100971225 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 179.44314121558043,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 179.42682490087864 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 179.49838294165508,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 179.48291846813035 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.1083057163401708,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.10728750427706268 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.0006035656509716015,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00059794573267588 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 386.3859147061728,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 386.34914341859786 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 386.4289652355371,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 386.3835798898247 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.17925942890648167,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1779651435611806 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.00046393882924743645,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004606329445600987 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 220.36515808064559,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 220.34504705391532 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 220.3970287797424,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 220.38182033250308 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 0.18168521731928106,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.17936192034070728 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.000824473428112401,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008140047745063221 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 386.4424914441395,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 386.4038044548391 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 386.45126621200734,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 386.3982317431336 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.06947163858325126,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.07168282061643157 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.0001797722562123928,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018551271956953388 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 48.83089965925677,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 48.826166811606875 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 48.83014892766212,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 48.82490675254921 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.04083801691978005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.03969853095124906 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.0008363150628955998,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008130585205351814 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 62.02282790507659,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.017352485692854 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 61.99144431946466,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 61.985795281140575 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.07996635871417548,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08051437908460923 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.0012893052673535097,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001298255663254628 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 2.1864098937500387,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.1862007943750066 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 2.1860616750000617,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.1858711562499966 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.0017711869739773169,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0017439526970855408 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.0008100891690255989,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0007977092962241394 ms\nthreads: 1"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "email": "37016233+Sklyvan@users.noreply.github.com",
            "name": "Sklyvan",
            "username": "Sklyvan"
          },
          "committer": {
            "email": "noreply@github.com",
            "name": "GitHub",
            "username": "web-flow"
          },
          "distinct": true,
          "id": "70530a8ce5cd21b58554dc62d3fbfd2687d0697fd1f8ef3bc7ed9c46b42de9bc",
          "message": "Merge pull request #15 from Sklyvan/fix/nonlinear-stage-protocol\n\nfix(dsp): enforce the ADAA order cap at compile time and harden RenderQuality defaults",
          "timestamp": "2026-12-04T21:36:11+01:00",
          "tree_id": "672c00a095a535e421294bcb1aa3ce51d8c6154dc226367e2db13b57b3bd41be",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/70530a8ce5cd21b58554dc62d3fbfd2687d0697fd1f8ef3bc7ed9c46b42de9bc"
        },
        "date": 1796416689015,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 567.8014599664331,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 567.7320825837675 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 565.4977651954791,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 565.4800463315071 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 4.4568878270729915,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.43158171761371 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.007849377187822783,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007805762354393353 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 1795.1286109851135,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1794.8827248657715 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 1792.6821657998967,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1792.3796294342878 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 7.959679367573062,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.850442787506003 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.004434044067296675,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004373791489966616 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 654.6369888436926,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 654.4760058247862 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 649.4065186366771,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 649.1308242181021 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 14.366080664413738,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.419729225265545 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.021945109899440655,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.022032479566754262 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 4082.417289509195,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4080.8597381724526 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 4076.7500897644763,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4076.682660906543 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 34.2289134078753,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 35.19186964229506 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.008384471988161318,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008623641070804157 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 731.5865866967258,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 731.4979772530737 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 726.0579566200005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 726.0151187664683 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 18.46233969915972,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 18.4483601260495 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.02523602815426297,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.025219974216917056 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 3691.599835496546,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3691.381316795249 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 3686.8069935898957,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3686.331507345077 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 20.431406866262368,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.456634061436166 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0055345670648818315,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0055417287746355156 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1011.0643699910281,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1011.0213347470766 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 994.4123286164664,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 994.376661665922 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 37.25944613057294,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37.24204276815525 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.03685170522911768,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.036836060217732156 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1102.469954575579,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1102.428299164139 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1110.8046431028947,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1110.7673288142475 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 13.550012506238705,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13.536653841331935 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.012290595721000932,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.012278942632001941 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 2713.8822747234813,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2713.785445638368 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 2701.9994141768752,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2701.953578435411 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 27.132964890336503,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27.12349608102524 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.00999784152136853,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009994709097072682 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 6611.383873650678,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6610.900181471031 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 6579.1390805467145,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6578.779824577978 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 91.87253317725254,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 91.94845461787936 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.013896112362104049,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.013908613364877543 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 9087.664732851334,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9087.211575182011 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 9063.89627679669,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9063.280587953774 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 130.24452956267152,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 130.1475299655571 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.014332013051917043,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.014322053458180911 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 17299.553037185153,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17298.20608934363 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 17291.37247317241,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17289.324232592855 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 92.01243057589463,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 92.2612177690187 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0053187750214190605,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00533357142888101 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 22268.666647698836,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 22267.401593323237 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 22197.003572332145,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 22195.96844967137 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 192.24682209678582,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 192.18854129167786 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.008633063898176944,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008630937044280218 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 7409.2617657111205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7408.884579399315 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 7428.788044175014,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7428.666542060074 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 88.55877172567688,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 88.58805550404294 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.011952442028099579,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011957003048794334 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 16045.446678151657,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16044.652650410839 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 16063.298414170655,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16062.878787878779 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 146.32837373355733,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 146.40380264557405 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.009119619831637716,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009124772336023443 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 31710.6669027345,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 31708.60681308838 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 31283.66167637793,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 31280.991214701942 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 1211.9789606885076,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1212.399628511826 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.03821991396163274,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.03823566376342284 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 146.2919331676555,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 146.28332582942744 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 145.35497174140838,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 145.34867070591324 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 3.6574750327808467,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.657058480254217 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.02500120788334417,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.02499983138555725 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 304.1956790674138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 304.176380154768 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 302.9132054718549,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 302.88813304637677 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 3.4836104308576106,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.476732896028571 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.01145187348333635,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011429989712743551 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 122.65763230139164,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 122.65063540764518 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 122.8323690499401,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 122.82236465130627 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 2.8642926930828314,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.8652035408551035 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.02335193203505473,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.023360690560894615 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 187.13202302154136,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 187.12095471434534 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 187.00009125930677,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 186.98813418641777 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 2.646443165191205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.647336253133824 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.014142118075037131,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01414772737331951 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 167.66379444574292,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 167.65565653320922 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 167.3955433119698,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 167.38692773806287 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 1.6669288241348763,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.6653607894066034 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.009942091729734202,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009933221603392361 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 184.0951011942973,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 184.08843530393258 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 183.51858697543167,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 183.51125457383506 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 1.5923887427311665,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.5932397100107714 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.008649815950564218,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008654751763087729 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 27.97259940377392,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27.971524751841038 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 27.872198431981207,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27.871242327469865 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.4186262118389328,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4183403953739206 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.014965581346095916,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01495593819376565 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 36.59074783641078,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36.58915923503774 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 36.59261552958608,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36.5917765314548 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.9847822529883438,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.9847533620956403 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.02691342241462486,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.026913801319398495 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 1.6671088023980758,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.6670276690647516 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 1.6677727386090773,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.6677022877697982 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.013817796449056102,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.013801964612753927 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.008288479089774883,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.008279385440853066 ms\nthreads: 1"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "email": "37016233+Sklyvan@users.noreply.github.com",
            "name": "Sklyvan",
            "username": "Sklyvan"
          },
          "committer": {
            "email": "noreply@github.com",
            "name": "GitHub",
            "username": "web-flow"
          },
          "distinct": true,
          "id": "1f8a014b2eaa2747950c1de06541d0220a9e77197af41ef7a051f6c3741a7f74",
          "message": "Merge pull request #16 from Sklyvan/build/fp-contract-off\n\nbuild: turn off floating-point contraction for GCC and clang (D-152)",
          "timestamp": "2026-12-04T22:18:12+01:00",
          "tree_id": "d4cce45c986ad1661a4bbc956a7f21da682ca0415fddb5286808aa07699c68b8",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/1f8a014b2eaa2747950c1de06541d0220a9e77197af41ef7a051f6c3741a7f74"
        },
        "date": 1796419208794,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 621.0719615475892,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 620.8974830247623 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 621.1526912437163,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 620.8968698972451 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 0.14711732104656025,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.11518219672776213 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.00023687644935696794,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018550920220620137 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 1915.151999780795,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1914.7446335950026 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 1914.134689627756,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1914.031948269012 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 2.435755331049873,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.495696160727065 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0012718339491218792,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0013034094034990477 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 698.9295730031171,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 698.7195975922391 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 698.6917488485811,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 698.0943157034064 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 3.207598064031372,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.190400992657693 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.004589300822183221,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004566067709638734 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 4360.546365971035,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4359.788635400303 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 4361.114873962165,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4360.314814122221 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 5.585240007227531,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.131924611473501 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.0012808578417635456,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011771039930247222 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 854.109103657261,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 853.916065927259 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 847.2540862365811,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 847.0806898158047 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 17.64537109494306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17.58065626810695 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.020659387681721555,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.020588272044063598 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 4175.050050446983,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4174.742028203384 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 4111.1747166756595,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4110.813745043286 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 151.02921262708873,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 151.09593701472664 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.03617422804570198,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.03619287994179401 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1221.3205917788912,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1221.2559959816217 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1206.2558402866764,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1206.1695176218375 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 22.347634647993964,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 22.347024980745452 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.018297926685608354,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01829839530309397 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1221.0815346965906,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1220.9369006444513 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1214.3196083763044,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1214.2681943431771 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 11.941788037898814,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.888246923408737 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.009779681125770247,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009736987158905365 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 3245.2340532237804,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3245.129604337853 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 3240.7824413354238,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3240.639758679413 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 12.281844956261908,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12.286613966855835 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.003784579095015121,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0037861704969909316 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 7760.073275421557,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7759.816082735348 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 7760.384694852422,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7760.104041234363 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 4.224447182720871,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.226568141955429 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.0005443823831020953,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005446737521729453 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 8751.314856572695,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8751.05871289599 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 8750.118745323034,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8749.832688949868 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 26.842464449064316,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26.855463786669862 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.003067249309274277,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003068824546576785 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 16874.120898357723,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16873.532305768604 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 16878.64253252229,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 16877.760213528243 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 11.518617337565134,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.627387763924505 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0006826202921591123,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006890903192776901 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 21899.40533774505,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21898.642371082587 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 21899.253714571198,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21898.089118491793 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 12.199955691879207,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12.385218517936877 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0005570907293474215,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005655701530744985 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 8084.788684003518,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8084.549324418127 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 8085.375965943162,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8085.028932025346 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 4.337218220333753,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.357854313448831 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.0005364664915627701,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005390349095015857 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 17780.310696442884,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17779.71473820942 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 17515.635491606725,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17514.913094524345 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 585.9642530804564,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 586.1884524724339 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0329557938038554,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.032969508290967585 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 35427.71408243106,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 35426.298775219824 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 35567.36250444696,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 35565.280124002915 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 374.02669148902646,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 373.75217803165555 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.010557460484714417,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010550133402394545 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 193.27305147347175,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 193.26746506327032 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 192.936236393626,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 192.93366842880693 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.6903553296044955,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6880697926485212 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0035719171624878712,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0035601946371225314 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 322.3950721490882,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 322.38708169763476 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 322.1855030328094,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 322.17970906078506 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 0.5197772935025677,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.5205179532286731 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.0016122370917077856,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0016145744751548835 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 202.93356293356962,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 202.92645788157955 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 202.8314100680569,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 202.8207292975398 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.31591235322855316,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3162800739975186 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.001556727968808034,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001558594563268276 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 196.848918036075,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 196.84008348485258 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 197.01160684974636,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 197.00801259761832 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.4855984265791474,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4840190076054219 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.002466858499522743,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0024589453481036984 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 244.10716093218144,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 244.0948983637365 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 243.40674957644418,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 243.39931014180866 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 1.19521147999167,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.1951465511880561 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.004896257346271488,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0048962373208108435 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 196.36459105038787,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 196.35857833887405 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 196.2438192818841,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 196.2370889315705 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.27436653335947736,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.274244715983275 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.0013972301823452168,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0013966525847930397 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 42.63071032379828,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 42.62874255909769 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 42.40616543809347,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 42.40401615552621 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.42587136882482285,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.42602535071059433 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.009989778861063999,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009993852155502378 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 51.07560364601174,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 51.07328706387718 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 50.89838189267794,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 50.89589177481293 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.3643494473801145,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3634289654716721 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.007133531889418302,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0071158326860210255 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 1.8150906279683299,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.8149929667546203 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 1.8140140659630504,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 1.8139401767810281 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.012287697700726831,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.012285233674068469 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.006769743345807871,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.006768750016720798 ms\nthreads: 1"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "email": "37016233+Sklyvan@users.noreply.github.com",
            "name": "Sklyvan",
            "username": "Sklyvan"
          },
          "committer": {
            "email": "noreply@github.com",
            "name": "GitHub",
            "username": "web-flow"
          },
          "distinct": true,
          "id": "fb678bfab296f821ed9cf5524bafb624fa2ecf343793684fd7149ceb4992e866",
          "message": "feat(dsp): acceptance tests for P1-DSP-002, 007, 010 and P1-ENG-001 (#18)\n\n* feat(dsp): acceptance tests for P1-DSP-002, 007, 010 and P1-ENG-001 and the fixes they found\n\nTests first, then the code they required:\n- Denormal guard: 1e-38 feedback tail at most 10x a normal signal (median timing), MXCSR/FPCR\n  restore from clean, FTZ-only, DAZ-only, rounding-mode and flushed states and nested guards.\n  Every block process() now holds ScopedNoDenormals, and the guard writes the control register\n  only when it must (D-154). MSVC ARM64 uses _ReadStatusReg/_WriteStatusReg on ARM64_FPCR.\n- Envelope: per-stage durations within 1 sample at 44.1 to 192 kHz, full tension sweep monotone\n  and bounded at every rate. The sweep found an overshoot at tension +-1e-7 on long segments; the\n  curved recursion now runs on e^{kx} - 1. NaN tension is linear (D-156).\n- DC blocker: 0.5 DC below 1e-3 after 1 s, -3 dB point within 10% of design at 44.1, 48 and\n  96 kHz. KickRenderer runs the blocker before its final clipper (D-155), so the output respects\n  the clipper ceiling.\n- Sub-blocks: kSubBlock == 32 asserted, host sizes 1 to 4096 and irregular patterns with\n  zero-length calls bit-identical at three rates, subBlocksRendered() equals ceil(n / 32).\n- Oscillator: NaN frequency holds the phase (D-157).\n- Benchmarks: BM_DenormalTail, BM_DcBlockerTail, BM_EnvelopeCurved.\n- KM_DSP_VERSION 2 (D-158).\n\n* docs: contracts for P1-DSP-002, 007, 010 and P1-ENG-001, decisions D-154 to D-158, progress\n\n* test(dsp): run the denormal guard block test on arm64 too, no platform skip\n\n* chore(features): evaluator flips P1-DSP-007, P1-DSP-010 and P1-ENG-001; P1-DSP-002 fails on restore coverage\n\n* test(dsp): raise the inexact flag inside the denormal guard so the restore test covers sticky flags\n\nThe restore sections never changed the register inside the guard's scope, so a\ndestructor restoring only the flush bits, or only when they differ, passed.\nStart states now clear the sticky flags; the no-flush-bits, already-flushed and\nnested sections divide volatile operands inside the scope and assert the MXCSR\ninexact flag (bit 5) is set there. arm64 keeps the FPCR check: the guard does\nnot manage FPSR, where the flags live.\n\n* fix(dsp): use a private KM_ARM64_FPCR constant instead of defining ARM64_SYSREG\n\nDefining ARM64_SYSREG / ARM64_FPCR could collide with winnt.h on MSVC ARM64\n(C4005). The value 0x5A20 equals ARM64_SYSREG(3, 3, 4, 4, 0). D-154 updated.\n\n* test(dsp): preset a sticky flag before the denormal guard so the restore test catches dropped flags\n\nThe start states cleared every sticky flag, so a destructor writing the saved\nword with bits 0 to 5 masked off still passed. On x86 the no-flush-bits,\nalready-flushed and nested sections now start with MXCSR ZE (bit 2) set,\nassert it is still set inside the scope, and keep the whole-word check on\nexit. Mutations restoring only the flush bits, restoring only when the flush\nbits differ, and dropping pre-existing flags each fail; the original passes.\n\n* chore(features): evaluator flips P1-DSP-002 (FTZ/DAZ guard, restore test kills every restore mutant)",
          "timestamp": "2026-12-05T01:30:19+01:00",
          "tree_id": "b4078d05ef5ec8c9d4c0c85d80b916698909c47f5c13e1e5c59273b7d04cd73d",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/fb678bfab296f821ed9cf5524bafb624fa2ecf343793684fd7149ceb4992e866"
        },
        "date": 1796430777347,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 681.0279449641324,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 680.9577918603892 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 680.9598895696641,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 680.8661631099033 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 0.25675226629264725,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.23409695207104084 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.0003770069469119503,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00034377600912897065 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 2243.515910164799,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2243.261949257964 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 2244.2343403952273,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2243.757723326359 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 2.4260543324626402,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.260885748008456 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0010813626600421266,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010078563267015346 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 958.7617185714043,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 958.7133776933945 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 958.5452194755568,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 958.5343411764203 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 2.3662871748755196,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.3410325781710966 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.0024680659740997884,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002441848244366296 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 5013.784450064076,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5013.68147346854 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 5012.540386420265,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5012.479450386494 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 4.776974253715862,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.758762885738473 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.0009527681736806243,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009491554082406215 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 1036.124490875775,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1036.1037373852007 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 1034.8619553730484,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1034.843463739684 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 3.6175224378707838,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.6064594662508433 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.003491397481409888,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0034807899403513495 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 4946.005435352669,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4945.902248442466 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 4946.2246933448905,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4946.147172739883 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 3.124657073389724,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.10002287673817 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0006317536675264337,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000626786119299954 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1273.5356995796078,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1273.5040544578874 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1273.6678186228658,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1273.6261391990827 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 1.4221993913696185,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4218279175022421 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.0011167330384527772,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011164690936987193 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1059.617196733327,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1059.5774694169013 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1059.1694241632595,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1059.106878209218 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 1.0472893930250333,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.0331098632256297 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.000988365794981151,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009750206030656381 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 2770.056847150725,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2769.988778637733 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 2769.2067215856696,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2769.169380321692 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 1.553553454094905,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.5235881780547929 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.0005608381126520515,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005500340614390814 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 6608.628329885856,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6608.337142531842 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 6607.2982522723905,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6607.21917756232 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 3.3236616329126045,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.255668920207706 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.000502927607213464,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004926608388748713 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 8136.235029506415,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8135.939125595638 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 8132.015837130571,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8131.501733273079 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 13.081259299090187,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 13.052855361850117 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.0016077779527816519,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0016043452587773033 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 14194.817299380931,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14194.523664400942 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 14192.040519427424,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14191.85744141229 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 17.20820056964568,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17.23452129889818 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0012122875699425995,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0012141669355289029 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 20065.84089541132,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20065.340835220297 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 20067.03866548177,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20066.64587692386 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 6.106329771758889,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.046102484342074 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0003043146710664536,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003013206969168184 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 8326.09868825143,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8325.925670753477 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 8325.11431972379,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8324.926556362312 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 2.9345956461955223,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.9860221997468495 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.00035245746610431045,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00035864146736690986 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 17662.187569367114,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17661.834996468628 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 17653.175865200355,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 17652.96281908991 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 19.66274650359329,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 19.628667524177427 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0011132679021989267,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011113605991734186 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 32440.197482700016,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 32439.223287353136 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 32457.175003484976,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 32455.315498583503 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 29.00062314924469,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28.922926437458962 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.000893971843565699,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008916035436870325 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 245.0913793206038,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 245.08048780060804 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 245.17865061811762,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 245.16956921636475 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.2723095787755828,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.2657761676901568 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0011110532713571083,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001084444420995221 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 394.1873251774354,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 394.1668202391625 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 394.277660912138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 394.2465927215729 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 0.1878970463703325,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.17819630758710114 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.0004766694268664129,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00045208347947445134 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 287.1624867639596,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 287.1488781292488 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 286.8450488918684,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 286.82718029256137 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.6664825335662558,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6640335484902236 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.002320924787484822,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0023125061564452116 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 222.84630352981222,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 222.83822714099352 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 222.84019111215844,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 222.8372477660646 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.10569445474923214,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.10862470332939311 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.00047429305792856655,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004874599153073697 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 292.9036437050387,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 292.89332271327316 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 292.6420442250699,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 292.6384170528194 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 0.6709226659855939,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6660291222485163 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.002290591736923662,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002273964855458733 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 264.190936967966,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 264.1833429007407 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 264.19392924498686,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 264.1882129557371 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.16731614317774396,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1668375793292743 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.000633315226850615,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006315219479676232 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 58.74957691677216,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 58.74717652407261 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 58.74148457811803,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 58.73889921337953 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.1122409254085532,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.11306889467341023 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.00191049759503051,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0019246694286163427 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 64.9123808931998,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 64.90975437948768 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 65.17262241043682,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 65.17015779772294 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.4888971820895656,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.4902338788648758 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.007531647666628454,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0075525455850407 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 3220.175450401374,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3220.0412992233173 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 3119.415452005773,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3119.290538342629 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 225.8226229100316,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 225.84131443059377 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.07012742826850764,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.07013615461549122 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 3139.827472155317,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3139.6832460126416 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 3118.8100953397898,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3118.6807270783384 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 46.66384288369053,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 46.676920301474595 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.014861913050164632,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.014866760957734737 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 132347.56618174183,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 132342.03842811257 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 132244.72114111477,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 132239.77366332943 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 202.48567897284113,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 201.95460279884824 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.0015299539297517909,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001526004927818524 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 199.07618520176635,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 199.0690877227028 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 199.1272276738834,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 199.11632896589953 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 0.0829106080621397,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08090031643415099 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.00041647677736093207,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004063931641001073 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 208.28695810970868,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 208.27804873841305 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 208.33412298667682,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 208.32302739100618 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 0.07987106985089401,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.07477129943278396 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.0003834664953377658,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00035899750302871824 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 223.1039237014425,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 223.09431068068722 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 223.077444913644,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 223.0649935736022 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 0.08117238368148665,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08098928924207086 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.00036383216545358244,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00036302713858978714 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 2.1560572018460546,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.1560249723077054 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 2.155689584615175,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.155657640000011 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.0009620629758718451,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0009513735394491142 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.0004462140313569183,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00044126276442466706 ms\nthreads: 1"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "email": "37016233+Sklyvan@users.noreply.github.com",
            "name": "Sklyvan",
            "username": "Sklyvan"
          },
          "committer": {
            "email": "noreply@github.com",
            "name": "GitHub",
            "username": "web-flow"
          },
          "distinct": true,
          "id": "3f578dac898956b05d0cc68f44096543aa0548dd2129c8f00debe6557eb6edea",
          "message": "feat(dsp): band-limited saw, square and triangle oscillators (P1-DSP-004) (#21)\n\nStateless 32-tap Kaiser windowed-sinc BLEP for saw and square and BLAMP for triangle, from tables generated by tools/dsp_design/design_blep.py. Aliasing at 5 kHz / 48 kHz: saw -121.4, square -118.9, triangle -131.1 dBFS. KM_DSP_VERSION 3. Decisions D-195 to D-197.",
          "timestamp": "2026-12-05T04:53:02+01:00",
          "tree_id": "e4cbfc782d6a0cfd5893eb667d6decd636da4d32880002f21c3e8f395db18e79",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/3f578dac898956b05d0cc68f44096543aa0548dd2129c8f00debe6557eb6edea"
        },
        "date": 1796442994208,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 789.2556799798563,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 789.0695355579813 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 787.9562156626276,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 787.7623704496475 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 3.1870637787517113,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.162606876594137 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.004038062518388278,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004008020502727604 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_mean",
            "value": 1544.8609708497816,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1544.5811552352955 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_median",
            "value": 1545.1366996052764,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1545.0561037963282 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_stddev",
            "value": 1.396945649969601,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.3571238744966974 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_cv",
            "value": 0.0009042533123231036,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008786355251692544 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_mean",
            "value": 1537.107817294834,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1536.034379398676 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_median",
            "value": 1533.6419160525065,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1533.3283193887094 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_stddev",
            "value": 10.292707884257043,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.258820885215872 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_cv",
            "value": 0.006696152194692006,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.006027743264991568 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_mean",
            "value": 875.5225364668877,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 875.4439959153593 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_median",
            "value": 876.1833848900736,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 876.1157713748496 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_stddev",
            "value": 1.4421757412509004,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4405965290230505 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_cv",
            "value": 0.00164721715453574,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0016455610361651644 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_mean",
            "value": 3712.744804059511,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3712.5391753016934 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_median",
            "value": 3713.741157093488,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3713.6431602063867 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_stddev",
            "value": 3.1999311349623363,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.165597363288025 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_cv",
            "value": 0.0008618774798266595,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008526771607819541 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_mean",
            "value": 787.9150076045205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 787.8671577121097 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_median",
            "value": 787.3030237824294,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 787.2471018329683 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_stddev",
            "value": 1.1531019379710226,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.1509803563204064 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_cv",
            "value": 0.001463485181576591,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0014608812476239554 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_mean",
            "value": 2172.942224955829,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2172.670632980506 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_median",
            "value": 2172.7333705717915,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2172.67062795959 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_stddev",
            "value": 0.4719520684555515,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3913559014583806 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_cv",
            "value": 0.00021719494565261406,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018012665864660396 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_mean",
            "value": 842.7141666015481,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 842.6395314143517 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_median",
            "value": 843.5820992588976,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 843.4677922499457 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_stddev",
            "value": 3.010782229323728,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.9933634402455995 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_cv",
            "value": 0.003572720560122357,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0035523653100173283 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_mean",
            "value": 3721.118619637114,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3720.5786819569307 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_median",
            "value": 3712.92388078687,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3712.571699593009 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_stddev",
            "value": 20.16286736221353,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 20.028568713030715 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_cv",
            "value": 0.005418496270398343,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0053831864409049895 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_mean",
            "value": 1196.8804112627997,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1196.649958361775 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_median",
            "value": 1196.7581996587096,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1196.5129027303715 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_stddev",
            "value": 1.1006863440945218,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.2054331827269498 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_cv",
            "value": 0.0009196293411914179,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.001007339844290973 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_mean",
            "value": 664.3611736492878,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 664.2776714691928 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_median",
            "value": 663.7336985781997,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 663.6812672985745 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_stddev",
            "value": 1.4290371737485286,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.3814319269353095 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_cv",
            "value": 0.002150994414527464,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0020796001224608015 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_mean",
            "value": 598.0881598980473,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 598.017709770604 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_median",
            "value": 596.9234137638146,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 596.8464231096016 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_stddev",
            "value": 2.4588672073561084,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2.4719091544408034 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_cv",
            "value": 0.004111211978808037,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.004133504934810396 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_mean",
            "value": 642.3604001828141,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 642.31281151737 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_median",
            "value": 641.0671096892188,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 640.9809716636192 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_stddev",
            "value": 3.021216154527484,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3.0418575228583653 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_cv",
            "value": 0.0047033038675292765,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.004735788339130932 us\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 3491.39940516156,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3491.1434903487943 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 3490.783256989107,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3490.2548952318452 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 2.4826611655383823,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.485511432033438 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0007110791053776618,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007119476580967215 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 1137.9282951938633,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1137.8426014283082 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 1138.112429172452,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1138.046266708826 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 2.1343278926606413,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.1236560968458074 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.0018756259965370017,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0018663882809274585 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 7313.3480203236295,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7312.759822220379 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 7312.903587935211,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7312.250539911693 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 18.114691228256497,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 18.21195334204224 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.0024769354853503723,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0024904350456996863 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 1264.7994937247865,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1264.7096430453037 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 1264.7304833250387,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1264.714540888135 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 2.876380636971786,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.855763291089544 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.002274179149535358,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0022580386785168573 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 7129.72467094231,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7129.15089595167 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 7129.443310600055,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7128.819203756597 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 1.285945660269364,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.3220524568556329 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0001803639999606612,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00018544318617331668 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1969.4389005211037,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1969.1766664183901 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1929.3388230036344,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1929.0821188472269 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 60.53440658025867,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 60.400348143706296 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.0307368797093637,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.030672894501418524 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1618.633805322413,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1618.5155599296845 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1618.6552516004517,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1618.5693324923686 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 1.0928646757978044,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.0873781249701282 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.0006751772218053474,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006718366828783336 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 4377.75438741306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4377.457389063992 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 4377.733353344208,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4377.600805442914 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 4.267001601970959,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.341844120863636 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.000974701005209306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009918643940911161 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 10377.729657721482,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10376.868443853007 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 10377.555688622702,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10377.471161380989 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 19.438654305290935,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 19.341617859430162 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.0018731124192301284,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0018639166492360846 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 15404.272728875334,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15403.000110195175 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 15403.262992021846,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15402.089654868498 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 4.686954818478545,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.630392899260723 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.00030426329765590555,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00030061629982044134 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 29027.865782603367,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29025.47773403524 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 29029.42820438472,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29026.806887406536 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 7.730619806369471,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.152760710694311 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0002663171954929768,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002808829120884509 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 36652.468784010314,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36649.975251151256 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 36646.55101506993,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36641.727971954766 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 39.87563723582663,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 39.52983676447742 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0010879386453013615,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010785774476951581 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 12646.538878973097,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12645.4487677358 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 12650.116844249862,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12649.288387689965 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 10.586152434117944,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.058786673051078 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.0008370790249748984,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008745270236092367 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 26814.774466779178,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26813.359528924495 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 26809.65589995472,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26809.08266840551 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 30.771585206175683,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 30.673053485957478 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0011475608435304425,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011439466752709371 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 57007.25172750999,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57004.13771186449 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 57007.32219687209,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57002.61408083454 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 9.23220842564732,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.422101230995903 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.00016194796531810593,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00014774543689383756 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 327.7018378173017,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 327.68323010427196 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 327.6017195382179,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 327.5859385454126 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.30704413093446725,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.30857638906660795 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0009369618827272145,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009416911233706283 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 525.9990076811962,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 525.960781047991 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 525.2734420868529,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 525.2180911095923 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 1.1305709145847163,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.13142918042118 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.0021493784172116662,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0021511664390009783 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 325.8284531086364,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 325.8083286286501 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 325.58642591571373,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 325.57139916577796 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 1.1023869698326458,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.0986655752930132 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.0033833354923889732,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0033721224374999035 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 487.05982827754497,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 487.0252692017607 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 486.99105970981674,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 486.95722841282 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 1.2773278933306045,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.281036035521572 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.0026225277043434073,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002630327657579663 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 376.18485292774426,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 376.1621794534186 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 376.3926794399857,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 376.3765581920298 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 0.349415147068915,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3519431552473723 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.000928838958691484,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009356154724506389 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 446.00674878503605,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 445.97890189605687 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 445.9616617507815,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 445.9295524243188 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.17526962380526814,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.17199891761253008 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.000392975272869119,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00038566604133353686 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 62.5952754925017,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.53272714281968 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 62.41520413794537,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.40860923377418 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.3992461537983474,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.30328348541162814 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.0063782154588675494,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004849996142323254 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 79.51029351003764,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 79.5036587411 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 79.54471887717577,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 79.53883842162415 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.08172496008215863,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08234640547817018 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.0010278538346967794,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001035756175024944 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 3773.2754289040413,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3773.022745525006 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 3773.010871498581,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3772.63955888778 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 0.978511030127766,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.9341677493747046 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.0002593266907133724,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00024759133786900016 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 3774.7011816306003,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3774.433712841646 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 3775.3158235043497,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3775.011266710044 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 1.8126867086839664,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.6480036488274095 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.00048021992244189223,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004366227556786743 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 6025.575535110212,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6025.117976435418 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 6025.717577092771,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6025.211049048654 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 0.7620688272842251,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.7228858058551528 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.00012647237145128353,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00011997869729396181 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 239.04226346601126,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 239.02172617076252 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 239.0438456742599,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 239.02406294963293 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 0.08363224844521415,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.09037493245680174 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.00034986385768182607,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00037810342141130653 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 255.53428210349003,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 255.51264179168749 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 255.52578734222033,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 255.49929619779482 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 0.07738293755394646,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.07299817991065664 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.00030282800772151103,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002856930263754624 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 256.6742248368879,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.65818136500224 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 256.6735415292192,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.6555611758669 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 0.021507010723698854,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.023586522237455058 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.0000837910808432993,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00009189857931671334 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 3.2297968746544,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.229538071889395 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 3.2262823456221668,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.2261209631336287 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.00614619936076106,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.006206789935139546 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.001902967771438792,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0019218816428159813 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_mean",
            "value": 2.5774508811808094,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.577238639852394 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_median",
            "value": 2.5755882140221003,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.575501402213957 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_stddev",
            "value": 0.005577160338740112,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.005556204033450264 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_cv",
            "value": 0.002163827981926485,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0021558748761304008 ms\nthreads: 1"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "name": "Sklyvan",
            "username": "Sklyvan",
            "email": "37016233+Sklyvan@users.noreply.github.com"
          },
          "committer": {
            "name": "GitHub",
            "username": "web-flow",
            "email": "noreply@github.com"
          },
          "id": "3f578dac898956b05d0cc68f44096543aa0548dd2129c8f00debe6557eb6edea",
          "message": "feat(dsp): band-limited saw, square and triangle oscillators (P1-DSP-004) (#21)\n\nStateless 32-tap Kaiser windowed-sinc BLEP for saw and square and BLAMP for triangle, from tables generated by tools/dsp_design/design_blep.py. Aliasing at 5 kHz / 48 kHz: saw -121.4, square -118.9, triangle -131.1 dBFS. KM_DSP_VERSION 3. Decisions D-195 to D-197.",
          "timestamp": "2026-12-05T03:53:02Z",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/3f578dac898956b05d0cc68f44096543aa0548dd2129c8f00debe6557eb6edea"
        },
        "date": 1796565648855,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 797.0304143959651,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 796.9742115964481 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 795.4058860549409,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 795.313909098454 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 4.517430756649407,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.532446716183963 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.00566782731882694,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0056870682265927446 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_mean",
            "value": 1563.441891589663,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1563.2461644069183 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_median",
            "value": 1562.822010234765,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1562.6650125443148 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_stddev",
            "value": 7.301978172584363,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.306767726111813 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_cv",
            "value": 0.004670450633224315,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004674099250954462 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_mean",
            "value": 1551.207628134005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1550.96560562875 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_median",
            "value": 1545.337445934921,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1545.2352222067188 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_stddev",
            "value": 14.111525303782603,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.186510883921898 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_cv",
            "value": 0.009097122169749635,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.009146889416784192 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_mean",
            "value": 884.7618555498245,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 884.6944286587059 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_median",
            "value": 883.4671541636887,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 883.3725727074398 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_stddev",
            "value": 7.186178022758275,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.178043382758743 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_cv",
            "value": 0.008122160757362796,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008113584928574093 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_mean",
            "value": 3719.67945122306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3719.338660971549 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_median",
            "value": 3717.993076378139,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3717.548617139696 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_stddev",
            "value": 3.557845210102946,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.526210158353738 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_cv",
            "value": 0.000956492422736346,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009480745045767458 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_mean",
            "value": 798.0462758226602,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 797.9817450820638 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_median",
            "value": 801.5613010558192,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 801.4763674256506 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_stddev",
            "value": 5.617984862363134,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.61760978430253 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_cv",
            "value": 0.007039673052257371,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007039772299208199 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_mean",
            "value": 2153.6237306459625,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2153.422060301824 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_median",
            "value": 2140.1072194017297,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2139.868060516782 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_stddev",
            "value": 67.65493287562907,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 67.64049388733295 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_cv",
            "value": 0.031414462941182636,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.03141069980394482 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_mean",
            "value": 857.6657977162831,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 857.5630964955993 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_median",
            "value": 858.2122457622693,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 858.1142103865243 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_stddev",
            "value": 7.103068679793959,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7.113220534061348 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_cv",
            "value": 0.008281860718600865,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008294690575106678 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_mean",
            "value": 3840.16764129035,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3839.6335566698813 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_median",
            "value": 3833.956353960077,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3833.429373350141 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_stddev",
            "value": 60.87753732605408,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 60.886679506984265 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_cv",
            "value": 0.015852833264747363,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0158574193626413 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_mean",
            "value": 1214.2264406250154,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1214.1330618055533 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_median",
            "value": 1211.2425711805486,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1211.1601979166721 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_stddev",
            "value": 8.32758776302187,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 8.326045323016103 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_cv",
            "value": 0.006858348232587736,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00685760530286057 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_mean",
            "value": 671.1997081967122,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 671.1449623915146 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_median",
            "value": 669.2418707810778,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 669.1709257473492 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_stddev",
            "value": 7.138526842128966,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.135386796304603 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_cv",
            "value": 0.010635473697251428,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.01063166260069781 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_mean",
            "value": 611.0780006974674,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 611.0283100261554 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_median",
            "value": 610.7723478639866,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 610.7233312990427 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_stddev",
            "value": 7.170380377388315,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 7.158195148935126 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_cv",
            "value": 0.011733985463728431,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.011714997540177338 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_mean",
            "value": 659.2299571295323,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 659.1895097856501 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_median",
            "value": 659.9548518172928,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 659.9157604846275 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_stddev",
            "value": 3.8405775300504326,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3.836763165103168 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_cv",
            "value": 0.005825854071883139,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005820425094978795 us\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 3538.1222676974853,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3537.8659942201543 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 3534.480547810889,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3534.085795544316 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 21.775713669691505,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 21.810410803751445 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0061545961451079404,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00616484932990207 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 1145.840688910695,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1145.7630622912507 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 1145.5531761541492,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1145.441929264449 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 4.731655199517428,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.7238790345659565 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.0041294180293210084,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004122910914163469 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 7315.160277542306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7314.596221991982 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 7311.153883185296,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7310.445114229838 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 12.796556093148322,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12.788654339057041 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.0017493199885768758,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001748374613024683 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 1275.689811486804,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1275.5876771199858 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 1270.7219029138262,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1270.6078518008237 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 14.93387836923545,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.901275453760277 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.011706512221674138,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011681890411017682 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 7222.430630290485,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7221.819948183863 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 7225.066312134969,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7224.330396383402 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 38.69297461800939,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 38.59210459785088 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0053573341993390896,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005343819823084343 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1952.0091994554707,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1951.8474553342726 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1953.6078585639666,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1953.4385490749712 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 22.153449078841557,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 22.134560981260044 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.01134904952549478,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011340312953641803 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1620.7486832232537,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1620.5902021185952 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1620.2691737698042,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1620.078424062244 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 1.9770381779082549,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.9733737489600824 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.0012198301922889318,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001217688312801283 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 4459.930151054376,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4459.637344905268 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 4460.0806047261185,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4459.841895623642 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 4.067108554140231,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.074585251774177 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.0009119220293570565,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009136584292956069 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 10550.773024080729,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10550.100024050735 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 10552.934296365067,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10551.82221988385 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 8.782899427619292,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.748844132447989 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.0008324413204201718,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008292664631144274 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 15581.615925662429,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15580.471314245073 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 15594.29946203168,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15592.5288991641 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 42.3289542843646,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 42.284412836440644 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.0027165959221629988,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0027139366957262983 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 29460.621511358106,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29458.33458928633 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 29442.481350361217,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29439.848611286718 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 60.39686815104651,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 61.09317420004713 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0020500880515287637,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002073884184283318 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 38405.30313393494,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 38402.80744519798 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 38413.20435050919,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 38410.80775915184 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 91.69673780425975,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 91.80191120920429 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0023876061460698767,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0023905000002983775 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 12722.776915324499,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12721.7349027363 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 12671.516305691257,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12671.07290498001 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 105.2114277580501,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 105.10490931082629 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.008269533330520292,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008261837722166291 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 26882.33701161734,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26880.422246079474 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 26900.369656070638,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26897.793067750037 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 26.30876266055468,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26.13674328112844 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0009786635235316489,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009723338064356673 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 57048.76981039946,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57045.09411669006 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 57034.21254780536,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57028.98657335849 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 43.21774056237088,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 43.727060124707855 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.0007575578002120684,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007665349808216787 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 329.2279210132444,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 329.20918347009484 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 329.1289589271948,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 329.1172964974168 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.2872334735891944,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.2869497206364574 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.000872445668353989,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008716334022392901 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 525.6511712309511,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 525.6226819473652 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 525.7732368120755,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 525.7427794792698 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 0.3113105875778165,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.31677844555095985 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.0005922379795117748,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006026727088285763 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 328.4881501944189,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 328.4670124592426 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 328.21209206213035,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 328.1992323963582 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.6506067278767882,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6524679949672663 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.0019806094298735594,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001986403414096954 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 485.6530764559672,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 485.6199730468679 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 485.68591837528146,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 485.6568827538813 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 0.3223402098384306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.3339856757507922 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.0006637252505238815,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006877511105140618 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 377.76977480918197,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 377.7432386501564 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 377.6644956663548,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 377.63466150320903 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 0.8823385403817297,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.8885053212664996 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.002335651497866429,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0023521408998385305 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 448.7873376254032,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 448.76176465701303 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 447.2864388213742,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 447.2727778182514 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 3.0426423092836936,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.0435102776724277 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.006779697318072165,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.006782017804031437 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 64.68130154003036,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 64.67625586315582 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 64.38768856440868,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 64.38133816872015 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.6745152336635366,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6752790903131203 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.01042828789161097,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.010440911912741182 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 81.49358784832052,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 81.4879920499574 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 81.43984003187356,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 81.43582033179612 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.19978634036090098,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1992406291474854 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.0024515590199900416,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002445030539289004 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 3818.7691496510292,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3818.477627129654 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 3794.5426691812545,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3794.251902067934 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 43.42731127123466,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 43.43151223009579 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.011372070310980482,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.011374038680106975 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 3823.7316275702115,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3823.4192377416484 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 3812.1142897582367,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3811.886564937881 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 34.089751992882555,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 34.02442310474145 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.008915309784579436,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.008898951694567092 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 6072.093942498979,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6071.589507219882 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 6076.960116070013,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6076.386414321102 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 35.68820771197199,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 35.69843179289238 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.005877413631924881,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00587958585646188 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 244.3339431517696,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 244.3146410957425 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 245.00943904460797,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 244.9858725202756 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 1.6984743955278003,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.6982397496392878 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.0069514467520085076,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.006951035525430416 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 260.0418114991462,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 259.9523010625386 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 260.42578067043223,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 260.40245237091233 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 3.1358536333780362,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.01515663430045 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.012059036257668633,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.01159888418750743 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 258.32671776630076,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 258.30826043165837 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 258.22819529940045,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 258.1942644512695 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 1.5471961864393442,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.5524111515195882 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.005989299906016841,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00600991679060266 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 3.2369625166666607,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.236685426851877 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 3.23341039814814,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.2330887824074828 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.011533507873572208,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.011533624882461709 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.003563065007453071,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0035634061891766074 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_mean",
            "value": 2.5888244904411764,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.5886040345588164 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_median",
            "value": 2.587759639705922,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.5876091875000387 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_stddev",
            "value": 0.011381249388976207,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.011326930789464744 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_cv",
            "value": 0.004396300108794422,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.004375690773191284 ms\nthreads: 1"
          }
        ]
      },
      {
        "commit": {
          "author": {
            "email": "37016233+Sklyvan@users.noreply.github.com",
            "name": "Sklyvan",
            "username": "Sklyvan"
          },
          "committer": {
            "email": "noreply@github.com",
            "name": "GitHub",
            "username": "web-flow"
          },
          "distinct": true,
          "id": "192d4db068c4de8dd4b8b99e353db37f1ddf137af0add4fec43b1903c6316374",
          "message": "feat(dsp): SIMD layer, comb filter, allpass disperser, phaser, resonator bank and ring modulator (P3) (#6)\n\nSIMD kernels with runtime dispatch and AVX2 symbol isolation (D-028), double-precision disperser cascade with an exact-zero float flush (D-175), comb filter with Thiran fractional delay, phaser with a dry tap from the chain input (D-164), resonator bank with an off-thread whole-bank solve published through a triple buffer and a float-checked resolved flag (D-176), ring modulator, and the D-051 state flush pinned per site (D-189). Evaluated: P3-DSP-007, 008 and 009 pass; 010 and 023 pass on merit and wait on their dependencies.",
          "timestamp": "2026-12-08T17:31:33+01:00",
          "tree_id": "a83eabd8a21033f7a2870e5117d6f56bcde358b34ad2eddf8dfe549246c0c4b6",
          "url": "https://github.com/Sklyvan/KicksMachine/commit/192d4db068c4de8dd4b8b99e353db37f1ddf137af0add4fec43b1903c6316374"
        },
        "date": 1796747820191,
        "tool": "googlecpp",
        "benches": [
          {
            "name": "BM_OscillatorSaw_mean",
            "value": 804.5808593921581,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 802.2723232559895 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_median",
            "value": 793.7126396903669,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 793.4981712543947 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_stddev",
            "value": 28.274538286963622,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 23.754450779908602 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSaw_cv",
            "value": 0.03514194745861139,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.02960896205854657 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_mean",
            "value": 1547.7149450786933,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1547.3418969847867 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_median",
            "value": 1548.424359435193,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1548.2572337127078 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_stddev",
            "value": 6.0239207206332726,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.934855076393734 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/55_cv",
            "value": 0.0038921383681069176,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003835516305710221 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_mean",
            "value": 1528.62035275999,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1528.181278655681 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_median",
            "value": 1528.2849924761592,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1528.2361801838354 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_stddev",
            "value": 1.7236973554135857,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4903259955469301 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSine/5000_cv",
            "value": 0.0011276163844746512,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009752285388929436 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_mean",
            "value": 874.3028778826838,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 874.1360699452459 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_median",
            "value": 874.41545580403,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 874.2430335382967 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_stddev",
            "value": 0.4295679258238791,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.44142556143488376 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/55_cv",
            "value": 0.0004913262173677983,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0005049849521282582 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_mean",
            "value": 3714.5973556862205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3714.251555088101 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_median",
            "value": 3714.7475578078506,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3714.5403951065878 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_stddev",
            "value": 3.8665372211294895,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.7933598468540586 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorTriangle/5000_cv",
            "value": 0.001040903454908964,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010212985821215013 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_mean",
            "value": 787.9714703960736,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 787.9129967197813 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_median",
            "value": 787.5820155950788,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 787.5054243742131 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_stddev",
            "value": 0.7413912807124348,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.7634691260154199 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/55_cv",
            "value": 0.0009408859439286231,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009689764341924485 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_mean",
            "value": 2188.3912060075318,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2188.240000745042 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_median",
            "value": 2191.39422094877,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2191.277084646213 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_stddev",
            "value": 8.695062208888551,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.662546415507338 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSawHz/5000_cv",
            "value": 0.003973266838679951,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0039586820515839 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_mean",
            "value": 842.6270171314711,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 842.5568583920992 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_median",
            "value": 842.5929256507688,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 842.5093480658139 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_stddev",
            "value": 0.6562019442189363,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6617081901399801 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/55_cv",
            "value": 0.0007787573040950243,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007853573127429723 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_mean",
            "value": 3781.1115911775405,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3780.7898743736223 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_median",
            "value": 3779.7985393034296,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3779.576095926971 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_stddev",
            "value": 5.049429330431807,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.082902824006111 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorSquare/5000_cv",
            "value": 0.001335435151454834,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001344402358474951 ns\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_mean",
            "value": 1195.7256902564127,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1195.6270153846156 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_median",
            "value": 1196.3898068375963,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1196.3094717948704 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_stddev",
            "value": 2.0901193997674015,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2.1151378177170037 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/sine_cv",
            "value": 0.0017479923838712489,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.001769061580660751 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_mean",
            "value": 664.4368491493371,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 664.3777455576565 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_median",
            "value": 662.8692495274096,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 662.802430056712 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_stddev",
            "value": 3.9428524433795977,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3.950634900946126 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/triangle_cv",
            "value": 0.005934126694549736,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005946368504005347 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_mean",
            "value": 598.5737333899731,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 597.6173111299925 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_median",
            "value": 596.5331852166494,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 596.3154333050128 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_stddev",
            "value": 4.934876426796169,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 3.5184953912701666 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/saw_cv",
            "value": 0.008244391879422944,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.005887539275957872 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_mean",
            "value": 641.0576557077646,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 640.9996637442914 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_median",
            "value": 640.5177369863062,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 640.4853305936075 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_stddev",
            "value": 1.351873488241667,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.3356024988482456 us\nthreads: 1"
          },
          {
            "name": "BM_OscillatorKickSweep2s/square_cv",
            "value": 0.0021088173211957365,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0020836243361604103 us\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_mean",
            "value": 3550.187569090205,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3549.9020347671576 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_median",
            "value": 3549.341712980587,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3549.2227179291795 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_stddev",
            "value": 3.768470323656776,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.717932105019263 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Tanh_cv",
            "value": 0.0010614848512419612,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001047333720369308 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_mean",
            "value": 1221.1481466732916,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1221.0731430807314 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_median",
            "value": 1218.465048313379,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1218.4285133045735 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_stddev",
            "value": 5.578498611404473,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.554641101036081 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1HardClip_cv",
            "value": 0.004568240656632594,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004548983107614575 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_mean",
            "value": 7494.348838399947,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7493.967592533333 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_median",
            "value": 7492.926805333355,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7492.681845333284 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_stddev",
            "value": 8.408752590444454,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 8.503334586932747 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1TanhSine_cv",
            "value": 0.0011220124352044087,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0011346906003977257 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_mean",
            "value": 1271.353384907708,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1271.2809145262277 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_median",
            "value": 1269.8634972347454,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1269.7931667260295 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_stddev",
            "value": 4.573909210609056,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.5680123401757005 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Cubic_cv",
            "value": 0.0035976694323593523,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0035932359936970155 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_mean",
            "value": 7157.722651460269,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7157.268749043627 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_median",
            "value": 7145.549113017607,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7145.16933764494 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_stddev",
            "value": 27.687662089178666,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27.75206496686867 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa1Overdrive_cv",
            "value": 0.0038682222597057484,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.003877465823897834 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_mean",
            "value": 1929.740227460495,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1929.6453279726823 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_median",
            "value": 1930.1589029024442,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1930.074847166375 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_stddev",
            "value": 2.543064841270991,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.5388803275648084 ns\nthreads: 1"
          },
          {
            "name": "BM_Adaa2Tanh_cv",
            "value": 0.0013178275526844465,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0013157238227981503 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_mean",
            "value": 1619.076220560499,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1618.9975556438922 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_median",
            "value": 1619.6699010056616,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1619.6151329168044 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_stddev",
            "value": 1.0161167447147326,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.0333047304801066 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/2/0_cv",
            "value": 0.0006275904320075609,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006382373629150728 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_mean",
            "value": 4375.895129438888,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4375.730253364384 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_median",
            "value": 4374.157488158792,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4374.0804450793385 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_stddev",
            "value": 6.456368767950421,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6.520222992368451 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/0_cv",
            "value": 0.0014754395562441888,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0014900879658555786 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_mean",
            "value": 10367.298291466304,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10366.807942292202 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_median",
            "value": 10370.675946115367,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 10370.14099883513 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_stddev",
            "value": 9.11020359085828,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.158891983853376 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/0_cv",
            "value": 0.0008787442335248727,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0008834823636009461 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_mean",
            "value": 15407.190588960317,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15406.429364380587 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_median",
            "value": 15406.828131877939,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15406.212056518887 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_stddev",
            "value": 3.671378704710598,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.467974963780167 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/4/1_cv",
            "value": 0.00023828995192291862,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00022509920253151376 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_mean",
            "value": 29027.901550323226,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29026.607627259295 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_median",
            "value": 29028.125725418497,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 29026.71762560146 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_stddev",
            "value": 14.560468450381364,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.450338544592139 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/8/1_cv",
            "value": 0.0005016025159496668,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004978307741005747 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_mean",
            "value": 37191.06677003649,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37189.05478265505 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_median",
            "value": 37228.95177244334,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 37226.49687215934 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_stddev",
            "value": 63.01958899925906,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.88565350026279 ns\nthreads: 1"
          },
          {
            "name": "BM_OversamplerRoundTrip/16/1_cv",
            "value": 0.0016944818869791519,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0016909720848724726 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_mean",
            "value": 12727.599883959127,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12726.913234094254 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_median",
            "value": 12722.381756205861,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 12721.57962395517 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_stddev",
            "value": 19.78861493446121,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 19.7632229376668 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/0_cv",
            "value": 0.0015547797789747647,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0015528685215455782 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_mean",
            "value": 26973.806581127465,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26972.443833082936 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_median",
            "value": 26986.08053018864,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 26984.622009015944 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_stddev",
            "value": 18.58773986009957,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 18.294800548471624 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/1_cv",
            "value": 0.0006891033271182682,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006782774546380634 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_mean",
            "value": 57413.190681003834,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57361.005262300445 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_median",
            "value": 57126.98664060091,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57123.600195503575 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_stddev",
            "value": 512.7336932516733,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 426.1142587767422 ns\nthreads: 1"
          },
          {
            "name": "BM_NonlinearStageTanh/2_cv",
            "value": 0.008930590464837556,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.007428640011244689 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_mean",
            "value": 327.55003132121806,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 327.5311852408611 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_median",
            "value": 327.1812837824184,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 327.1675407491246 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_stddev",
            "value": 0.7128881756559685,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.711268070578244 ns\nthreads: 1"
          },
          {
            "name": "BM_FastTanh_cv",
            "value": 0.0021764253014430685,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0021716041178038944 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_mean",
            "value": 501.19619381009124,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 501.1676674943791 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_median",
            "value": 501.0420014854876,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 501.0204173101118 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_stddev",
            "value": 1.11894601301906,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.1105837283129902 ns\nthreads: 1"
          },
          {
            "name": "BM_StdTanh_cv",
            "value": 0.00223255089890615,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0022159923721045837 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_mean",
            "value": 324.9943654591011,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 324.9791359757383 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_median",
            "value": 324.62582641930766,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 324.6024207099731 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_stddev",
            "value": 0.6522635083719306,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6544628321247725 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2_cv",
            "value": 0.002006999436591816,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.002013861074988002 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_mean",
            "value": 447.4537596627726,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 447.4351985406755 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_median",
            "value": 446.51491524466337,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 446.4908779302614 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_stddev",
            "value": 2.5418263134122077,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.5440697968660837 ns\nthreads: 1"
          },
          {
            "name": "BM_StdExp2_cv",
            "value": 0.005680645784109349,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.005685895533394892 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_mean",
            "value": 376.71513816115964,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 376.69630357461125 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_median",
            "value": 376.61162526376063,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 376.58414167931227 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_stddev",
            "value": 0.692436616308751,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6954258749446572 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2_cv",
            "value": 0.0018380907645195955,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001846118128437956 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_mean",
            "value": 486.7263201078766,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 486.70368944833325 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_median",
            "value": 487.0209776863993,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 486.98997225078466 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_stddev",
            "value": 0.86029038924395,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.8569537050910767 ns\nthreads: 1"
          },
          {
            "name": "BM_StdLog2_cv",
            "value": 0.0017675033251813416,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0017607298314553823 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_mean",
            "value": 62.76573319047374,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.762668706905515 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_median",
            "value": 62.774744314719044,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 62.772425190323304 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_stddev",
            "value": 0.02785550475470201,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.028516530094639853 ns\nthreads: 1"
          },
          {
            "name": "BM_FastExp2Block_cv",
            "value": 0.0004438011529343495,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004543549642193959 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_mean",
            "value": 82.44532791997923,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 82.44168952115191 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_median",
            "value": 82.42946667771989,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 82.4273737653414 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_stddev",
            "value": 0.11914259696794716,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.12004608624946497 ns\nthreads: 1"
          },
          {
            "name": "BM_FastLog2Block_cv",
            "value": 0.001445110353416096,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0014561332615419652 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_mean",
            "value": 3773.1341464729894,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3772.9150127198927 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_median",
            "value": 3772.4790930062745,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3772.2962875128687 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_stddev",
            "value": 1.4392314563726005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4093011652103467 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/0_cv",
            "value": 0.00038144189962552755,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00037353111863348923 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_mean",
            "value": 3772.8751646243823,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3772.724248008846 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_median",
            "value": 3772.263603737511,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3772.1273669803827 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_stddev",
            "value": 1.4407993367760914,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4354570543348733 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/1_cv",
            "value": 0.00038188364944736613,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0003804828977608086 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_mean",
            "value": 6035.812326727938,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6035.559206325959 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_median",
            "value": 6024.494144675018,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6024.283129264483 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_stddev",
            "value": 24.78478236877189,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 24.79725317902363 ns\nthreads: 1"
          },
          {
            "name": "BM_DenormalTail/2_cv",
            "value": 0.004106287774889767,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004108526207983058 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_mean",
            "value": 239.06613843555374,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 239.05731308701243 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_median",
            "value": 238.95656685504005,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 238.94378479081837 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_stddev",
            "value": 0.24673485186859662,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.24619146814868803 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/0_cv",
            "value": 0.001032077790201602,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.001029842864748835 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_mean",
            "value": 255.54778966257945,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 255.5376605342833 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_median",
            "value": 255.50994398136777,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 255.5031309250122 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_stddev",
            "value": 0.08941480490447976,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.08826585035039454 ns\nthreads: 1"
          },
          {
            "name": "BM_DcBlockerTail/1_cv",
            "value": 0.000349894651886997,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00034541229721617747 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_mean",
            "value": 256.7463109417258,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.72939340510317 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_median",
            "value": 256.7045512601296,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 256.69420645278956 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_stddev",
            "value": 0.16375935228414082,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.1605281400276655 ns\nthreads: 1"
          },
          {
            "name": "BM_EnvelopeCurved_cv",
            "value": 0.0006378255316833339,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000625281499319254 ns\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_mean",
            "value": 3.231522945622165,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.2312964672811524 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_median",
            "value": 3.224707880184313,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 3.2246048847926323 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_stddev",
            "value": 0.022201722954385154,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.02215058466187519 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2s_cv",
            "value": 0.006870359062268908,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.006855014662431435 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_mean",
            "value": 2.591809056617641,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.5915264566176646 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_median",
            "value": 2.5837935257352407,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 2.5836989080882944 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_stddev",
            "value": 0.0197816791661016,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.019495257641088583 ms\nthreads: 1"
          },
          {
            "name": "BM_RenderKick2sSaw_cv",
            "value": 0.007632382916323729,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.007522692886775641 ms\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_mean",
            "value": 514.9666973476781,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 514.9450578929188 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_median",
            "value": 514.9140181304866,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 514.9026904374489 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_stddev",
            "value": 0.3376832473107949,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.34045532028634395 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/0_cv",
            "value": 0.000655738029371653,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006611488256231417 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_mean",
            "value": 1109.465858017294,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1109.4061229626225 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_median",
            "value": 1109.8641937593104,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1109.812140187702 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_stddev",
            "value": 1.0965471487633056,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.08289433646006 ns\nthreads: 1"
          },
          {
            "name": "BM_CombFilter/1_cv",
            "value": 0.000988355919958569,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0009761027220295454 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_mean",
            "value": 311.7442641677985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 311.73133963037947 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_median",
            "value": 311.65669102887944,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 311.6459486279087 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_stddev",
            "value": 0.21780147350396334,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.22068161413799606 ns\nthreads: 1"
          },
          {
            "name": "BM_RingModulator_cv",
            "value": 0.0006986543091189969,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0007079224514277542 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_mean",
            "value": 6942.826347031948,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6942.513934881783 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_median",
            "value": 6942.275848719406,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 6941.919257494343 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_stddev",
            "value": 1.27490440796504,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.246540760775808 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/0_cv",
            "value": 0.0001836290214157611,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00017955178375843393 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_mean",
            "value": 27582.633366169146,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27581.616194491544 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_median",
            "value": 27581.773828756122,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 27580.660427911913 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_stddev",
            "value": 3.8910340111330775,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.132702915600841 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/0_cv",
            "value": 0.0001410682569527802,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00014983541524394797 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_mean",
            "value": 110174.774791502,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 110169.73013375273 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_median",
            "value": 110170.9040125848,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 110163.93406766537 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_stddev",
            "value": 13.985674597081285,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14.209665673533555 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/0_cv",
            "value": 0.00012694080494875698,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0001289797629192897 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_mean",
            "value": 3640.8437015267023,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3640.698928970834 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_median",
            "value": 3640.9402273142114,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3640.7510676480138 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_stddev",
            "value": 0.6673571534755585,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.6357719907933748 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/1_cv",
            "value": 0.00018329739153474727,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0001746291036960579 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_mean",
            "value": 14394.357169582538,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14393.723401106143 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_median",
            "value": 14393.973891412985,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14393.390292540062 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_stddev",
            "value": 3.7129307658322346,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3.723830447177508 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/1_cv",
            "value": 0.00025794349286248233,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002587121027274524 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_mean",
            "value": 57414.02296533069,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57411.32487501008 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_median",
            "value": 57422.259650848806,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 57418.54405376492 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_stddev",
            "value": 15.023171213625435,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 15.355013150196962 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/1_cv",
            "value": 0.0002616637963637758,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0002674561714718531 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_mean",
            "value": 2347.0472431987314,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2346.9475145460538 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_median",
            "value": 2342.1334486531528,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2341.9743274033967 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_stddev",
            "value": 11.51464021607489,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.50631941270548 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/8/2_cv",
            "value": 0.0049060112656198075,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004902674363781429 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_mean",
            "value": 9192.05593812371,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9191.653238260289 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_median",
            "value": 9190.400751129066,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9189.868460447504 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_stddev",
            "value": 5.683372660813406,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.63208782091459 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/32/2_cv",
            "value": 0.0006182917835869373,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0006127393707011274 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_mean",
            "value": 36581.12606640024,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36579.84328640479 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_median",
            "value": 36579.53335784815,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 36578.133116200785 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_stddev",
            "value": 5.600335284123955,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5.330746601530296 ns\nthreads: 1"
          },
          {
            "name": "BM_AllpassDisperser/128/2_cv",
            "value": 0.0001530935727336142,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00014572907160352743 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_mean",
            "value": 3154.1853206712503,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3154.0664388218693 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_median",
            "value": 3153.8613298751006,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3153.683944146479 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_stddev",
            "value": 1.2897412351975919,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.315912262845411 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/6_cv",
            "value": 0.0004088983696503662,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004172113328522466 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_mean",
            "value": 5091.327598686164,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5091.117560025596 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_median",
            "value": 5091.438477414007,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 5091.2620923201885 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_stddev",
            "value": 1.8967557837085856,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.8984446382295157 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/12_cv",
            "value": 0.0003725464030635253,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.000372893498499369 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_mean",
            "value": 7173.895981895995,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7173.595871305934 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_median",
            "value": 7159.527289110641,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7159.186405619516 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_stddev",
            "value": 32.87169113873324,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 32.83453854605252 ns\nthreads: 1"
          },
          {
            "name": "BM_Phaser/16_cv",
            "value": 0.004582125419951456,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00457713803998762 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_mean",
            "value": 14211.36090967961,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14204.34947798631 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_median",
            "value": 14170.444682745248,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 14169.577695046968 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_stddev",
            "value": 64.74577870193815,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 58.3413937749361 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/0_cv",
            "value": 0.0045559168550732285,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004107290789018724 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_mean",
            "value": 28152.865958303177,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28151.58783707634 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_median",
            "value": 28147.729533930204,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 28147.00788859443 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_stddev",
            "value": 11.469207755920404,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 11.510128975801875 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/0_cv",
            "value": 0.00040739041534553855,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0004088625139873194 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_mean",
            "value": 3777.4851286646176,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3777.2955384374536 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_median",
            "value": 3777.9463262959857,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3777.6377308380115 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_stddev",
            "value": 1.5286467981092489,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 1.4903864705140513 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/1_cv",
            "value": 0.0004046731478859964,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00039456443250150783 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_mean",
            "value": 7274.590715257432,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7274.071988949792 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_median",
            "value": 7273.332360546879,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 7273.009222428892 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_stddev",
            "value": 2.9816655364489812,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2.9262169874977113 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/1_cv",
            "value": 0.0004098739919752952,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.00040228045473608096 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_mean",
            "value": 2051.587560955679,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2051.473038602326 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_median",
            "value": 2047.7149526972262,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 2047.56278869881 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_stddev",
            "value": 9.619069645183087,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 9.606079304260293 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/16/2_cv",
            "value": 0.004688598151132431,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.004682527687911968 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_mean",
            "value": 3797.007628520461,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3796.7839055899262 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_median",
            "value": 3795.2907797185326,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 3794.957366842648 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_stddev",
            "value": 4.205261662095484,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 4.176265336207139 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBank/32/2_cv",
            "value": 0.0011075199403099707,
            "unit": "ns/iter",
            "extra": "iterations: 5\ncpu: 0.0010999481245320577 ns\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_mean",
            "value": 73.34550835077565,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 73.34031532021821 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_median",
            "value": 73.34723545416313,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 73.3423666806201 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_stddev",
            "value": 0.06834903266488937,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.06716931945597633 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/0_cv",
            "value": 0.0009318775505380562,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0009158580674585579 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_mean",
            "value": 200.81725044425215,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 200.8010773860705 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_median",
            "value": 200.74371281169158,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 200.72242848954187 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_stddev",
            "value": 0.16813238170684505,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.16638653683220267 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/1_cv",
            "value": 0.0008372407317344456,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0008286137654147112 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_mean",
            "value": 546.184676034329,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 546.1536332552771 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_median",
            "value": 546.2500491803212,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 546.204200624517 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_stddev",
            "value": 0.13225963369821306,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.11957723642524505 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/2_cv",
            "value": 0.00024215185724086523,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.00021894432105581837 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_mean",
            "value": 221.47105633892042,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 221.45383768574237 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_median",
            "value": 221.40084192223225,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 221.38486215619508 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_stddev",
            "value": 0.1622927368314274,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.1626249571067988 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/3_cv",
            "value": 0.0007327943412301626,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.000734351496484673 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_mean",
            "value": 425.94884826747136,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 425.91899841945195 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_median",
            "value": 425.9768887537868,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 425.9463234042536 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_stddev",
            "value": 0.18459160627144197,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.18158382711240573 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/4_cv",
            "value": 0.0004333656659062711,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.000426334180410471 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_mean",
            "value": 613.9951169284593,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 613.9546783595131 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_median",
            "value": 611.8723027923545,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 611.834457242613 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_stddev",
            "value": 4.748687704305194,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 4.762790108366469 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/5_cv",
            "value": 0.007734080570641566,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.007757559761728089 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_mean",
            "value": 290.98847536352366,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 290.970854756961 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_median",
            "value": 290.7401952638201,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 290.7211865392497 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_stddev",
            "value": 0.6133929469707392,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.6079644540731095 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/6_cv",
            "value": 0.00210796302569868,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0020894341963593696 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_mean",
            "value": 1066.0264310502475,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1065.8860094368101 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_median",
            "value": 1065.5671613394304,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1065.4873150684764 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_stddev",
            "value": 1.6950969252797052,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.5552304863789754 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/7_cv",
            "value": 0.001590107783359272,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.001459096444281808 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_mean",
            "value": 2294.398383713418,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2294.273544625371 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_median",
            "value": 2294.233325732923,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2294.0752671009304 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_stddev",
            "value": 1.3556706041528055,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 1.3374266148631615 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/8_cv",
            "value": 0.0005908610351959417,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0005829412181456105 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_mean",
            "value": 2842.802407317036,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2842.6635552844755 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_median",
            "value": 2841.9719512195256,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 2841.8028414633436 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_stddev",
            "value": 4.022968450848883,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 4.043649145782174 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankRetune/9_cv",
            "value": 0.001415141777175311,
            "unit": "us/iter",
            "extra": "iterations: 5\ncpu: 0.0014224860125515311 us\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_mean",
            "value": 34.29522880001059,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.293526899995186 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_median",
            "value": 34.33675249999624,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.33651099999224 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_stddev",
            "value": 0.1313886804733358,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.1333027983308201 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/1/iterations:2_cv",
            "value": 0.0038311066894907327,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.0038871125364139435 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_mean",
            "value": 36.5190898000094,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 36.51814689999355 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_median",
            "value": 36.61144300002661,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 36.607919999994465 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_stddev",
            "value": 0.16932054795442003,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.16894631776973257 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/1/iterations:2_cv",
            "value": 0.004636494197464266,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.004626366125104842 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_mean",
            "value": 34.50826010000014,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.50565119999851 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_median",
            "value": 34.54615300000796,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 34.54574599999205 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_stddev",
            "value": 0.10592497445730842,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.10573800852652035 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/1/iterations:2_cv",
            "value": 0.003069554192252885,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.003064367860025343 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_mean",
            "value": 20.55455289999486,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.55163489999927 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_median",
            "value": 20.463851999977578,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.458807000011348 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_stddev",
            "value": 0.1987390981423782,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.19855763649827196 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/0/2/iterations:2_cv",
            "value": 0.009668860184374427,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.00966140345838272 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_mean",
            "value": 22.775148499999887,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 22.774027699989574 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_median",
            "value": 22.718452499987052,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 22.717336999988902 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_stddev",
            "value": 0.23537707502633443,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.23463600080496558 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/1/2/iterations:2_cv",
            "value": 0.010334820650075481,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.010302788944314537 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_mean",
            "value": 20.566877799996067,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.56539529999668 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_median",
            "value": 20.582007999990992,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 20.581830999987005 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_stddev",
            "value": 0.14280568824332301,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.14440088230553072 ms\nthreads: 1"
          },
          {
            "name": "BM_ResonatorBankAudioPath/2/2/iterations:2_cv",
            "value": 0.006943479201463935,
            "unit": "ms/iter",
            "extra": "iterations: 5\ncpu: 0.007021546641778095 ms\nthreads: 1"
          }
        ]
      }
    ]
  }
}