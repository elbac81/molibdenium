#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// O logótipo do Tonedraw para o cabeçalho do Palco (v1.16; escolha do utilizador entre quatro alternativas: «design c»): o nome na letra
// dos títulos do site (Bricolage Grotesque, peso 760, apertada 3,5 %; licença SIL OFL, ver distribuir/site/assets/fontes/OFL.txt), com
// «tone» claro e «draw» em âmbar. As letras vêm convertidas em linhas, as mesmas do distribuir/site/logo.svg. Até à v1.15 era o nome com
// o «o» desenhado como um botão de amp e «GUITAR MODELER» por baixo, que em pequeno se lia mal (queixa dele, com captura): está no
// histórico do Git.
namespace logotipo
{
    // A área do desenho (o viewBox).
    inline const juce::Rectangle<float> area { 5.0f, -726.0f, 4523.0f, 748.0f };
    inline juce::Path corte() { return {}; }   // (o logótipo de antes tinha um risco transparente no botão; este não corta nada)

    inline std::unique_ptr<juce::Drawable> cria()
    {
        static const char* const svg =
            "<svg xmlns='http://www.w3.org/2000/svg' viewBox='5 -726 4523 748'>"
            "<path id='tone' fill='#ECE8E0' d='"
            "M265.1 12.7Q174.3 12.7 131.2 -35.7Q88.1 -84.2 88.1 -190.3V-405.9H12.9L15.7 -525.9H69.1Q100.3 -526.9 116.4 -535.9Q132.4 -544.9 136.3 -569.5L148.9 -643."
            "9H236.5V-526.9H365.5V-401.3H236.5V-196.8Q236.5 -162.2 253.2 -146Q269.9 -129.9 303.9 -129.9Q322.9 -129.9 340.2 -134Q357.5 -138.1 369.5 -145.9V-2.7Q337."
            "8 7.4 311.5 10.1Q285.1 12.7 265.1 12.7ZM669.6 13.9Q590.3 13.9 529.3 -17.3Q468.3 -48.4 433.6 -110.3Q398.9 -172.2 398.9 -264.6Q398.9 -357.3 433.8 -418.6"
            "Q468.6 -479.9 530 -510.4Q591.5 -540.8 670.4 -540.8Q749.5 -540.8 810.9 -509.8Q872.4 -478.7 907.2 -417.3Q942 -355.9 942 -263.3Q942 -168.9 906.3 -107.1Q8"
            "70.7 -45.3 808.8 -15.7Q746.9 13.9 669.6 13.9ZM674.5 -98.9Q711.7 -98.9 736.7 -116.1Q761.7 -133.3 774.4 -168.2Q787.1 -203.1 787.1 -254Q787.1 -307.8 773."
            "4 -345.1Q759.8 -382.4 733.2 -402.4Q706.7 -422.4 665.6 -422.4Q630.4 -422.4 604.9 -405.3Q579.3 -388.3 566.6 -353.4Q553.9 -318.6 553.9 -266.6Q553.9 -183."
            "4 585.8 -141.2Q617.6 -98.9 674.5 -98.9ZM1004.7 0V-318.3V-526.9H1130L1130.9 -371.1H1150.5Q1163.6 -427.5 1187.6 -465.6Q1211.5 -503.7 1248.4 -522.3Q1285."
            "3 -540.8 1335.1 -540.8Q1427.4 -540.8 1475.5 -476.1Q1523.7 -411.5 1523.7 -271.5V0H1368.7V-254.5Q1368.7 -337.1 1344.7 -375Q1320.8 -413 1274.1 -413Q1235."
            "1 -413 1209.7 -389.3Q1184.2 -365.6 1171.6 -326.5Q1158.9 -287.5 1158.7 -239.5V0ZM1855.8 13.9Q1790.3 13.9 1738.8 -3.7Q1687.3 -21.3 1651.3 -55.4Q1615.3 -"
            "89.5 1596.6 -139.3Q1577.9 -189.1 1577.9 -253.6Q1577.9 -316.4 1596.2 -369.2Q1614.5 -422 1648.6 -460.4Q1682.7 -498.9 1732.6 -519.8Q1782.6 -540.8 1845.1 "
            "-540.8Q1907.9 -540.8 1955.7 -520.6Q2003.5 -500.5 2034.8 -460.9Q2066.1 -421.4 2081.1 -364.3Q2096.1 -307.2 2091.3 -233.3L1679.1 -230.3V-312.1L2002.9 -31"
            "5.1L1948.5 -275.9Q1955.3 -327.2 1942 -359.7Q1928.6 -392.1 1902.9 -407.3Q1877.2 -422.4 1846.9 -422.4Q1810.7 -422.4 1783.5 -402.9Q1756.2 -383.4 1740.8 -"
            "346.5Q1725.4 -309.6 1725.4 -256.4Q1725.4 -173.4 1761.4 -135.2Q1797.5 -97.1 1855 -97.1Q1882.5 -97.1 1901.1 -104.6Q1919.6 -112.1 1931.6 -123.8Q1943.6 -1"
            "35.5 1950.5 -149.9Q1957.5 -164.3 1961.7 -178.1L2095.6 -149.2Q2087.4 -112.3 2069.9 -82.4Q2052.3 -52.6 2023 -30.8Q1993.7 -8.9 1952.8 2.5Q1911.8 13.9 185"
            "5.8 13.9Z"
            "'/>"
            "<path id='draw' fill='#F0A83C' d='"
            "M2357.6 13.9Q2291.5 13.9 2242.3 -19.8Q2193.1 -53.4 2165.5 -115.8Q2137.9 -178.1 2137.9 -264.3Q2137.9 -344.1 2161.8 -406.1Q2185.8 -468 2233.2 -503.5Q228"
            "0.5 -538.9 2350.1 -538.9Q2400.7 -538.9 2435.2 -520.4Q2469.8 -501.9 2492.6 -465.9Q2515.4 -429.8 2529.1 -375.9H2553.4Q2546.7 -409.5 2540.8 -440.1Q2535 -"
            "470.7 2531.6 -497.6Q2528.1 -524.5 2528.1 -544.9V-718.1H2683.1V-257.7V0H2556.1L2554.9 -154.3H2533.4Q2522.3 -95.9 2499 -58.7Q2475.6 -21.5 2440.2 -3.8Q24"
            "04.9 13.9 2357.6 13.9ZM2411.9 -111.1Q2443.5 -111.1 2465.7 -124.9Q2487.9 -138.8 2501.6 -160.5Q2515.3 -182.1 2521.7 -207Q2528.1 -231.8 2528.1 -253.6V-27"
            "3.7Q2528.1 -292.9 2523.1 -312.4Q2518.1 -332 2508.3 -350.7Q2498.6 -369.4 2484.2 -384.1Q2469.7 -398.9 2450.6 -407.3Q2431.5 -415.8 2408.5 -415.8Q2374.3 -"
            "415.8 2350.1 -397.1Q2325.9 -378.3 2313.1 -344.3Q2300.3 -310.2 2300.3 -264.1Q2300.3 -217.9 2313.6 -183.5Q2326.9 -149.1 2352.4 -130.1Q2377.9 -111.1 2411"
            ".9 -111.1ZM2775.7 0V-248.5V-526.9H2902.8L2904.6 -347.8H2924.3Q2931.5 -416.7 2950.9 -458.3Q2970.4 -500 3006.4 -519.5Q3042.5 -539 3095.7 -539Q3103.9 -53"
            "9 3114.2 -538.4Q3124.5 -537.8 3137.9 -535.5L3132 -371.1Q3116.1 -378.9 3098 -381.4Q3079.8 -383.9 3065.9 -383.9Q3026.8 -383.9 2998.3 -367.9Q2969.9 -351."
            "9 2953.1 -319.7Q2936.3 -287.5 2930.6 -239.9V0ZM3297.3 13.9Q3253.4 13.9 3219.4 -3.5Q3185.4 -20.9 3166.3 -54.3Q3147.3 -87.7 3147.3 -135.9Q3147.3 -180.1 "
            "3164.3 -209.4Q3181.4 -238.8 3214.4 -256.5Q3247.4 -274.3 3294.2 -286Q3341.1 -297.7 3401.5 -306.6Q3431.3 -311.6 3451.1 -316.2Q3471 -320.7 3481.1 -330.9Q"
            "3491.2 -341 3491.2 -360.5Q3491.2 -386.7 3472.4 -405.5Q3453.7 -424.3 3412.1 -424.3Q3383.9 -424.3 3360.7 -414.3Q3337.5 -404.3 3320.9 -384.9Q3304.3 -365."
            "4 3296.4 -336.9L3160.3 -377.5Q3172.7 -418.9 3195.7 -449.7Q3218.7 -480.5 3251.2 -501Q3283.8 -521.5 3326 -531.2Q3368.1 -540.8 3415.9 -540.8Q3494.5 -540."
            "8 3544.3 -515.7Q3594.1 -490.5 3618.3 -437.8Q3642.5 -385.1 3642.5 -302.4V-218.1Q3642.5 -182.5 3644 -146Q3645.5 -109.5 3648 -73Q3650.5 -36.5 3654.5 0H35"
            "18.3Q3514.3 -23.9 3510.5 -56.3Q3506.7 -88.8 3504.7 -122.7H3486.4Q3472.3 -84.7 3446 -53.1Q3419.6 -21.5 3382.1 -3.8Q3344.7 13.9 3297.3 13.9ZM3365.7 -96."
            "1Q3384 -96.1 3402.9 -102.6Q3421.9 -109.2 3439.4 -121.1Q3457 -133.1 3471.6 -150.9Q3486.2 -168.7 3494.1 -190.2L3492.2 -271.3L3514.8 -266.3Q3496.1 -253.9"
            " 3472.7 -246.8Q3449.3 -239.7 3425 -235.6Q3400.7 -231.5 3377.2 -226.9Q3353.7 -222.3 3335.3 -214.9Q3316.9 -207.6 3306.3 -194.9Q3295.7 -182.2 3295.7 -160"
            "Q3295.7 -130.8 3315.3 -113.4Q3334.8 -96.1 3365.7 -96.1ZM3801.3 0 3672.3 -526.9H3832.9L3901.6 -121.1H3921.2L4005 -526.9H4188.7L4275.3 -121.1H4295.7L436"
            "1.7 -526.9H4519.5L4390.4 0H4177.8L4101.4 -402.1H4083.1L4011.3 0Z"
            "'/>"
            "</svg>";

        if (auto xml = juce::parseXML (juce::String (svg)))
            return juce::Drawable::createFromSVG (*xml);
        return {};
    }

    // Desenha o logótipo com 4x4 amostras por píxel: as curvas ficam mais suaves.
    inline juce::Image rasteriza (juce::Drawable& logo, int largura, int altura)
    {
        constexpr int amostras = 4;
        juce::Image grande (juce::Image::ARGB, largura * amostras, altura * amostras, true, juce::SoftwareImageType());
        {
            juce::Graphics g (grande);
            // Tudo menos o risco do botão: o corte fica transparente.
            const auto paraImagem = juce::RectanglePlacement (juce::RectanglePlacement::stretchToFit)
                                        .getTransformToFit (area, grande.getBounds().toFloat());
            juce::Path fora;
            fora.addRectangle (grande.getBounds().toFloat().expanded (1.0f));
            fora.addPath (corte(), paraImagem);
            fora.setUsingNonZeroWinding (false);
            g.reduceClipRegion (fora);
            logo.drawWithin (g, grande.getBounds().toFloat(), juce::RectanglePlacement::stretchToFit, 1.0f);
        }

        juce::Image imagem (juce::Image::ARGB, largura, altura, true, juce::SoftwareImageType());
        const juce::Image::BitmapData origem (grande, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData destino (imagem, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < altura; ++y)
        {
            for (int x = 0; x < largura; ++x)
            {
                int a = 0, r = 0, v = 0, b = 0;
                for (int linha = 0; linha < amostras; ++linha)
                {
                    auto* p = reinterpret_cast<const juce::PixelARGB*> (origem.getPixelPointer (x * amostras, y * amostras + linha));
                    for (int coluna = 0; coluna < amostras; ++coluna)
                    {
                        a += p[coluna].getAlpha();
                        r += p[coluna].getRed();
                        v += p[coluna].getGreen();
                        b += p[coluna].getBlue();
                    }
                }
                const int n = amostras * amostras;
                reinterpret_cast<juce::PixelARGB*> (destino.getPixelPointer (x, y))
                    ->setARGB ((juce::uint8) (a / n), (juce::uint8) (r / n), (juce::uint8) (v / n), (juce::uint8) (b / n));
            }
        }
        return imagem;
    }
}
